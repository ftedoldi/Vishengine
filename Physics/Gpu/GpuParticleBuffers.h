#pragma once

#include "Physics/Particles/ParticleRange.h"
#include "Platform/Gpu/GpuBuffer.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

class GpuDevice;

// The particles of a GpuParticleSolver: their buffers on the GPU, an element for each place, and what the CPU knows of them.
// Positions: xyz and the inverse mass. Velocities: xyz and the radius. Links: see ParticleCells.glsl.
class GpuParticleBuffers {
public:
    explicit GpuParticleBuffers(GpuDevice& device);

    // The new places are still, fixed particles that do not collide.
    void Grow(uint32_t capacity);

    // Writes an object in its places, at rest.
    void Add(ParticleRange particles, std::span<const glm::vec3> positions, std::span<const float> inverseMasses, float radius, uint32_t group,
             float selfDistance);

    // Its places become fixed and still.
    void Remove(ParticleRange particles);

    // Binds the positions, the velocities, the corrections and the links.
    void Bind() const;

#pragma region Moving

    // Not of a fixed particle.
    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    // Where a fixed particle is now on the GPU.
    void SetFixedPosition(uint32_t particle, glm::vec3 position);

    // Before a step: the positions become the previous ones.
    void KeepPreviousPositions();

    // A shader moved the particles: the positions are read back when they are next asked for.
    void MarkMoved();

    // The contacts wrote the positions in the other buffer: it becomes the one of the positions, and is bound.
    void SwapPositions();

    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Reading back

    // Waits for the GPU if they moved since the last read.
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    // Always waits.
    [[nodiscard]] std::vector<glm::vec3> ReadVelocities() const;

    // Always waits.
    [[nodiscard]] std::vector<uint32_t> ReadLinks() const;

#pragma endregion

#pragma region Getters

    // Used and free places.
    [[nodiscard]] std::size_t GetCount() const;

    // Without waiting: exact for the fixed particles, for the others as of the last read.
    [[nodiscard]] std::span<const glm::vec3> GetKnownPositions() const;

    // 0 for the fixed particles.
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    [[nodiscard]] std::span<const float> GetRadii() const;

    // 0: collides with everything.
    [[nodiscard]] std::span<const uint32_t> GetGroups() const;

    [[nodiscard]] std::span<const float> GetSelfDistances() const;

    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    [[nodiscard]] const GpuBuffer& GetPreviousPositionBuffer() const;

    [[nodiscard]] const GpuBuffer& GetVelocityBuffer() const;

    // Where the contacts write the positions.
    [[nodiscard]] const GpuBuffer& GetNextPositionBuffer() const;

    // How many times the positions were read back.
    [[nodiscard]] uint32_t GetReadCount() const;

#pragma endregion

private:
    // Sends the particles of a range, as the mirror has them.
    void _upload(ParticleRange particles);

    GpuDevice& _device;

    GpuBuffer _positionBuffer;

    GpuBuffer _previousPositionBuffer;

    GpuBuffer _velocityBuffer;

    GpuBuffer _correctionBuffer;

    GpuBuffer _nextPositionBuffer;

    GpuBuffer _linkBuffer;

    // The CPU mirror.
    std::vector<glm::vec3> _positions{};

    std::vector<glm::vec3> _previousPositions{};

    std::vector<float> _inverseMasses{};

    std::vector<float> _radii{};

    std::vector<uint32_t> _groups{};

    std::vector<float> _selfDistances{};

    bool _arePositionsStale{false};

    bool _arePreviousPositionsStale{false};

    uint32_t _readCount{0};

    // Scratch memory kept from call to call.
    std::vector<glm::vec4> _transfer{};

    std::vector<uint32_t> _linkTransfer{};
};
