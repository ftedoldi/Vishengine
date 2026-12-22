#pragma once

#include "Physics/Gpu/GpuParticleMirror.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/// @brief The particles of a GpuParticleSolver in buffers of the GPU, an element for each place, and what the CPU knows of them.
class GpuParticleBuffers {
public:
    explicit GpuParticleBuffers(GpuDevice& device);

#pragma region Particles

    /// @brief The new places hold still, fixed particles that do not collide.
    void Grow(uint32_t capacity);

    /// @brief Puts an object in its places, at rest.
    /// @param group The particles of a group do not collide with each other. 0 is no group: they collide with everything.
    void Add(ParticleRange particles, std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision, uint32_t group);

    /// @brief Its places hold still, fixed particles that do not collide.
    void Remove(ParticleRange particles);

    /// @brief The shaders find the positions, the velocities, the corrections and the links.
    void Bind() const;

#pragma endregion

#pragma region Moving

    /// @brief Does nothing to a fixed particle.
    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    /// @brief A shader moved a fixed particle here: the CPU knows it without reading it back.
    void SetFixedPosition(uint32_t particle, glm::vec3 position);

    /// @brief Before a step: the positions become the previous ones.
    void KeepPreviousPositions();

    /// @brief A shader moved the particles: the positions are read back when they are next asked for.
    void MarkMoved();

    /// @brief The contacts wrote the positions in GetNextPositionBuffer(): it becomes the one of the positions, and is bound.
    void SwapPositions();

    /// @note Waits for the GPU.
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Reading back

    /// @note Waits for the GPU if the particles moved since the last read.
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    /// @note Waits for the GPU if the particles moved since the last read.
    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    /// @note Waits for the GPU.
    [[nodiscard]] std::vector<glm::vec3> ReadVelocities() const;

    /// @note Waits for the GPU.
    [[nodiscard]] std::vector<uint32_t> ReadLinks() const;

    /// @brief How many times the positions were read back.
    [[nodiscard]] uint32_t GetReadCount() const;

#pragma endregion

#pragma region Getters

    /// @brief Used and free places.
    [[nodiscard]] std::size_t GetCount() const;

    /// @brief What is known without waiting. Its positions are exact for the fixed particles, and as of the last read for the others.
    [[nodiscard]] const GpuParticleMirror& GetMirror() const;

    /// @brief A vec4 for each particle: the position and the inverse mass.
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    /// @brief A vec4 for each particle: the position before the last step and the inverse mass.
    [[nodiscard]] const GpuBuffer& GetPreviousPositionBuffer() const;

    /// @brief A vec4 for each particle: the velocity and the radius.
    [[nodiscard]] const GpuBuffer& GetVelocityBuffer() const;

    /// @brief Where the contacts write the positions.
    [[nodiscard]] const GpuBuffer& GetNextPositionBuffer() const;

#pragma endregion

private:
    // Sends the particles of a range, at rest where the mirror has them.
    void _upload(ParticleRange particles);

    GpuDevice& _device;

    GpuParticleMirror _mirror{};

    GpuBuffer _positionBuffer;

    GpuBuffer _previousPositionBuffer;

    GpuBuffer _velocityBuffer;

    GpuBuffer _correctionBuffer;

    GpuBuffer _nextPositionBuffer;

    GpuBuffer _linkBuffer;

    // The ones of the mirror are not the ones of the GPU any more.
    bool _arePositionsStale{false};

    bool _arePreviousPositionsStale{false};

    uint32_t _readCount{0};
};
