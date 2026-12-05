#include "ClothVertexWriter.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <limits>

namespace {

// As local_size_x in the shader.
constexpr uint32_t GroupSize{64};

// The groups that a dispatch can have in each direction, on any OpenGL 4.6.
constexpr uint32_t MaxGroups{65535};

// Where the shader finds each buffer.
constexpr GLuint PositionBinding{0};
constexpr GLuint PreviousPositionBinding{1};
constexpr GLuint ClothBinding{2};
constexpr GLuint VertexBinding{3};
constexpr GLuint NormalBinding{4};
constexpr GLuint BoundsBinding{5};

// The smallest three and the largest three.
constexpr uint32_t NumbersInABox{6};

// What the shader reads a cloth as.
static_assert(sizeof(ClothVertexWriter::Cloth) == 80);

// The float that the shader made this integer of: see Sortable() there.
float FromSortable(const uint32_t sortable) {
    return std::bit_cast<float>((sortable & 0x80000000u) != 0u ? sortable ^ 0x80000000u : ~sortable);
}

}

ClothVertexWriter::ClothVertexWriter(const std::filesystem::path& shadersDirectory) : _shader{shadersDirectory / "ClothVertices.glsl"} {
    for (auto* const buffer : {&_clothBuffer, &_boundsBuffer, &_unreadBoundsBuffer}) {
        glCreateBuffers(1, buffer);
    }
}

ClothVertexWriter::~ClothVertexWriter() {
    if (_boundsSync) {
        glDeleteSync(_boundsSync);
    }
    for (const auto buffer : {_clothBuffer, _boundsBuffer, _unreadBoundsBuffer}) {
        glDeleteBuffers(1, &buffer);
    }
}

#pragma region Writing

void ClothVertexWriter::Write(const std::span<const Cloth> cloths, const std::span<const entt::entity> owners, const Particles& particles,
                              const Vertices& vertices) {
    assert(owners.size() == cloths.size());
    if (cloths.empty()) {
        return;
    }
    glNamedBufferData(_clothBuffer, static_cast<GLsizeiptr>(cloths.size_bytes()), cloths.data(), GL_DYNAMIC_DRAW);

    // Every vertex makes the box of its cloth smaller than the largest and larger than the smallest: it starts inside out.
    _sortableBounds.resize(cloths.size() * NumbersInABox);
    for (auto cloth{0uz}; cloth < cloths.size(); ++cloth) {
        std::ranges::fill_n(_sortableBounds.begin() + cloth * NumbersInABox, 3, std::numeric_limits<uint32_t>::max());
        std::ranges::fill_n(_sortableBounds.begin() + cloth * NumbersInABox + 3, 3, 0u);
    }
    const auto areBoundsAwaited{_boundsSync != nullptr};
    const auto boundsBuffer{areBoundsAwaited ? _unreadBoundsBuffer : _boundsBuffer};
    glNamedBufferData(boundsBuffer, static_cast<GLsizeiptr>(_sortableBounds.size() * sizeof(uint32_t)), _sortableBounds.data(), GL_DYNAMIC_READ);

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PositionBinding, particles.Positions);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PreviousPositionBinding, particles.PreviousPositions);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ClothBinding, _clothBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VertexBinding, vertices.Positions);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, NormalBinding, vertices.Normals);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, BoundsBinding, boundsBuffer);

    // A row of invocations for each cloth, as long as the cloth with the most vertices needs.
    const auto mostVertices{std::ranges::max(cloths, {}, &Cloth::VertexCount).VertexCount};
    const auto groupsForACloth{(mostVertices + GroupSize - 1) / GroupSize};
    assert(groupsForACloth <= MaxGroups);
    _shader.UseProgram();
    _shader.SetUniformFloat("Alpha", particles.Alpha);
    const auto clothCount{static_cast<uint32_t>(cloths.size())};
    for (uint32_t first{0}; first < clothCount; first += MaxGroups) {
        _shader.SetUniformUint("FirstCloth", first);
        glDispatchCompute(groupsForACloth, std::min(MaxGroups, clothCount - first), 1);
    }
    // What is drawn, read back or sent next sees what it wrote.
    glMemoryBarrier(GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);

    if (!areBoundsAwaited) {
        _boundsSync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        _awaitedOwners.assign(owners.begin(), owners.end());
    }
}

std::span<const ClothVertexWriter::ClothBounds> ClothVertexWriter::TakeBounds() {
    _bounds.clear();
    if (!_boundsSync) {
        return {};
    }
    // Asked without waiting. Flushed, or what nobody waits for might never be sent to the GPU.
    const auto state{glClientWaitSync(_boundsSync, GL_SYNC_FLUSH_COMMANDS_BIT, 0)};
    if (state != GL_ALREADY_SIGNALED && state != GL_CONDITION_SATISFIED) {
        return {};
    }
    glDeleteSync(_boundsSync);
    _boundsSync = nullptr;

    _sortableBounds.resize(_awaitedOwners.size() * NumbersInABox);
    glGetNamedBufferSubData(_boundsBuffer, 0, static_cast<GLsizeiptr>(_sortableBounds.size() * sizeof(uint32_t)), _sortableBounds.data());
    for (auto cloth{0uz}; cloth < _awaitedOwners.size(); ++cloth) {
        const auto* const numbers{_sortableBounds.data() + cloth * NumbersInABox};
        _bounds.push_back({.Owner = _awaitedOwners[cloth],
                           .Bounds = Box{glm::vec3{FromSortable(numbers[0]), FromSortable(numbers[1]), FromSortable(numbers[2])},
                                         glm::vec3{FromSortable(numbers[3]), FromSortable(numbers[4]), FromSortable(numbers[5])}}});
    }
    return _bounds;
}

#pragma endregion
