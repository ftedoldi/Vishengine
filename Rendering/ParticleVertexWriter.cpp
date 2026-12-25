#include "ParticleVertexWriter.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuConstants.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <limits>

namespace {

// The smallest three and the largest three.
constexpr uint32_t NumbersInABox{6};

static_assert(sizeof(WrittenObject) == 112, "WrittenObject must match its std430 layout in the shaders");

// The block PushConstants of ParticleVertices.glsl (std140).
struct WriteConstants {
    float Alpha{};
    uint32_t FirstObject{};
};

// The block PushConstants of StoreBounds.glsl (std140).
struct StoreConstants {
    uint32_t ObjectCount{};
};

// As FromSortable() of SortableFloat.glsl.
float FromSortable(const uint32_t sortable) {
    return std::bit_cast<float>((sortable & 0x80000000u) != 0u ? sortable ^ 0x80000000u : ~sortable);
}

}

ParticleVertexWriter::ParticleVertexWriter(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::string_view shader)
    : _device{device},
      _pipeline{GpuPipeline::Compute(device, spirvDirectory / shader)},
      _boundsPipeline{GpuPipeline::Compute(device, spirvDirectory / "StoreBounds.spv")},
      _objectBuffer{device, GpuBufferUsage::Storage},
      _boundsBuffer{device, GpuBufferUsage::Storage},
      _boundsReadback{device} {}

#pragma region Writing

void ParticleVertexWriter::Write(const std::span<const WrittenObject> objects, const std::span<const entt::entity> owners, const uint32_t invocationCount,
                                 const ParticleSource& particles, const VertexTarget& vertices) {
    assert(owners.size() == objects.size());
    if (objects.empty()) {
        return;
    }
    _objectBuffer.SetData(objects);

    // Every vertex makes the box of its object smaller than the largest and larger than the smallest: it starts inside out.
    _sortableBounds.resize(objects.size() * NumbersInABox);
    for (auto object{0uz}; object < objects.size(); ++object) {
        const auto box{std::span{_sortableBounds}.subspan(object * NumbersInABox, NumbersInABox)};
        std::ranges::fill(box.first(3), std::numeric_limits<uint32_t>::max());
        std::ranges::fill(box.last(3), 0u);
    }
    _boundsBuffer.SetData(_sortableBounds);

    auto& commands{_device.GetCommands()};
    commands.BindStorageBuffer(VE::Bindings::VertexWriterPositionBinding, particles.Positions);
    commands.BindStorageBuffer(VE::Bindings::VertexWriterPreviousPositionBinding, particles.PreviousPositions);
    commands.BindStorageBuffer(VE::Bindings::VertexWriterObjectBinding, _objectBuffer);
    commands.BindStorageBuffer(VE::Bindings::VertexWriterVertexBinding, vertices.Positions);
    commands.BindStorageBuffer(VE::Bindings::VertexWriterNormalBinding, vertices.Normals);
    commands.BindStorageBuffer(VE::Bindings::VertexWriterBoundsBinding, _boundsBuffer);

    // A row of invocations for each object.
    commands.Use(_pipeline);
    const auto objectCount{static_cast<uint32_t>(objects.size())};
    for (uint32_t first{0}; first < objectCount; first += VE::Gpu::MaxDispatchGroups) {
        commands.SetPushConstants(WriteConstants{.Alpha = particles.Alpha, .FirstObject = first});
        commands.DispatchFor(invocationCount, std::min(VE::Gpu::MaxDispatchGroups, objectCount - first));
    }

    commands.BindStorageBuffer(VE::Bindings::VertexWriterMeshBoundsBinding, vertices.MeshBounds);
    commands.Use(_boundsPipeline);
    commands.SetPushConstants(StoreConstants{.ObjectCount = objectCount});
    commands.DispatchFor(objectCount);

    // Some boxes are awaited already: the ones of this call are not asked for.
    if (!_boundsReadback.IsPending()) {
        _boundsReadback.Request(_boundsBuffer, 0, _sortableBounds.size() * sizeof(uint32_t));
        _awaitedOwners.assign(owners.begin(), owners.end());
    }
}

std::span<const ObjectBounds> ParticleVertexWriter::TakeBounds() {
    _bounds.clear();
    // Asked without waiting.
    if (!_boundsReadback.IsReady()) {
        return {};
    }
    _sortableBounds.resize(_awaitedOwners.size() * NumbersInABox);
    _boundsReadback.Take(std::span{_sortableBounds});
    for (auto object{0uz}; object < _awaitedOwners.size(); ++object) {
        const auto* const numbers{_sortableBounds.data() + object * NumbersInABox};
        _bounds.push_back({.Owner = _awaitedOwners[object],
                           .Bounds = Box{glm::vec3{FromSortable(numbers[0]), FromSortable(numbers[1]), FromSortable(numbers[2])},
                                         glm::vec3{FromSortable(numbers[3]), FromSortable(numbers[4]), FromSortable(numbers[5])}}});
    }
    return _bounds;
}

#pragma endregion
