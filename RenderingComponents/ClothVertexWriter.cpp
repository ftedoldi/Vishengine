#include "ClothVertexWriter.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <limits>

namespace {

// As local_size_x in the shader.
constexpr uint32_t GroupSize{64};

// The groups that a dispatch can have in each direction, on any device (Vulkan guarantees 65,535).
constexpr uint32_t MaxGroups{65535};

// The smallest three and the largest three.
constexpr uint32_t NumbersInABox{6};

// What the shader reads a cloth as.
static_assert(sizeof(ClothToWrite) == 80);

// The block PushConstants of ClothVertices.glsl (std140).
struct WriteConstants {
    float Alpha{};
    uint32_t FirstCloth{};
};

// The float that the shader made this integer of: see Sortable() there.
float FromSortable(const uint32_t sortable) {
    return std::bit_cast<float>((sortable & 0x80000000u) != 0u ? sortable ^ 0x80000000u : ~sortable);
}

}

ClothVertexWriter::ClothVertexWriter(GpuDevice& device, const std::filesystem::path& spirvDirectory)
    : _device{device},
      _pipeline{GpuPipeline::Compute(device, spirvDirectory / "ClothVertices.spv")},
      _clothBuffer{device, GpuBufferUsage::Storage},
      _boundsBuffer{device, GpuBufferUsage::Storage},
      _boundsReadback{device} {}

#pragma region Writing

void ClothVertexWriter::Write(const std::span<const ClothToWrite> cloths, const std::span<const entt::entity> owners, const ClothParticleBuffers& particles,
                              const ClothVertexBuffers& vertices) {
    assert(owners.size() == cloths.size());
    if (cloths.empty()) {
        return;
    }
    _clothBuffer.SetData(cloths);

    // Every vertex makes the box of its cloth smaller than the largest and larger than the smallest: it starts inside out.
    _sortableBounds.resize(cloths.size() * NumbersInABox);
    for (auto cloth{0uz}; cloth < cloths.size(); ++cloth) {
        const auto box{std::span{_sortableBounds}.subspan(cloth * NumbersInABox, NumbersInABox)};
        std::ranges::fill(box.first(3), std::numeric_limits<uint32_t>::max());
        std::ranges::fill(box.last(3), 0u);
    }
    _boundsBuffer.SetData(_sortableBounds);

    auto& commands{_device.GetCommands()};
    commands.BindStorageBuffer(VE::Bindings::ClothWriterPositionBinding, particles.Positions);
    commands.BindStorageBuffer(VE::Bindings::ClothWriterPreviousPositionBinding, particles.PreviousPositions);
    commands.BindStorageBuffer(VE::Bindings::ClothWriterClothBinding, _clothBuffer);
    commands.BindStorageBuffer(VE::Bindings::ClothWriterVertexBinding, vertices.Positions);
    commands.BindStorageBuffer(VE::Bindings::ClothWriterNormalBinding, vertices.Normals);
    commands.BindStorageBuffer(VE::Bindings::ClothWriterBoundsBinding, _boundsBuffer);

    // A row of invocations for each cloth, as long as the cloth with the most vertices needs.
    const auto mostVertices{std::ranges::max(cloths, {}, &ClothToWrite::VertexCount).VertexCount};
    const auto groupsForACloth{(mostVertices + GroupSize - 1) / GroupSize};
    assert(groupsForACloth <= MaxGroups);
    commands.Use(_pipeline);
    const auto clothCount{static_cast<uint32_t>(cloths.size())};
    for (uint32_t first{0}; first < clothCount; first += MaxGroups) {
        commands.SetPushConstants(WriteConstants{.Alpha = particles.Alpha, .FirstCloth = first});
        commands.Dispatch(groupsForACloth, std::min(MaxGroups, clothCount - first), 1);
    }

    // Some boxes are awaited already: the ones of this call are not asked for.
    if (!_boundsReadback.IsPending()) {
        _boundsReadback.Request(_boundsBuffer, 0, _sortableBounds.size() * sizeof(uint32_t));
        _awaitedOwners.assign(owners.begin(), owners.end());
    }
}

std::span<const ClothBounds> ClothVertexWriter::TakeBounds() {
    _bounds.clear();
    // Asked without waiting.
    if (!_boundsReadback.IsReady()) {
        return {};
    }
    _sortableBounds.resize(_awaitedOwners.size() * NumbersInABox);
    _boundsReadback.Take(std::span{_sortableBounds});
    for (auto cloth{0uz}; cloth < _awaitedOwners.size(); ++cloth) {
        const auto* const numbers{_sortableBounds.data() + cloth * NumbersInABox};
        _bounds.push_back({.Owner = _awaitedOwners[cloth],
                           .Bounds = Box{glm::vec3{FromSortable(numbers[0]), FromSortable(numbers[1]), FromSortable(numbers[2])},
                                         glm::vec3{FromSortable(numbers[3]), FromSortable(numbers[4]), FromSortable(numbers[5])}}});
    }
    return _bounds;
}

#pragma endregion
