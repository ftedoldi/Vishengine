#pragma once

#include "Physics/Contacts/CollidingObjects.h"
#include "Physics/Gpu/GpuParticleBuffers.h"
#include "Physics/Gpu/GpuParticleMirror.h"
#include "Physics/Gpu/GpuStepUniforms.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <cstdint>
#include <filesystem>

/// @brief The contacts between the particles of a GpuParticleSolver: which ones can touch others in a step, the grid they are found in, and
/// how they are pushed apart in a substep. See Docs/Physics.md.
class GpuContacts {
public:
    /// @param spirvDirectory Where the compiled shaders are.
    GpuContacts(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Objects

    /// @param capacity How many particles there is room for.
    void Grow(uint32_t capacity);

    void OnAdded(ParticleCollision collision, uint32_t particleCount);

    /// @pre It was added with the same values.
    void OnRemoved(ParticleCollision collision, uint32_t particleCount);

    /// @brief Whether any two particles can touch. If not, a step does not need this class.
    [[nodiscard]] bool CanParticlesTouch() const;

#pragma endregion

#pragma region Steps

    [[nodiscard]] ContactStepSizes PrepareStep(const GpuParticleMirror& particles);

    void Bind() const;

    /// @brief Tells apart the particles of the objects that have something else to touch in the step. It binds its own buffer where the
    /// constraints are.
    /// @return How many dispatches it made.
    [[nodiscard]] uint32_t FindSearchingParticles(uint32_t particleCount);

    /// @brief The end of a substep: takes the particles out of each other and of the colliders, and finds their velocities. It binds its own
    /// buffers where the constraints and the fixed moves are.
    /// @return How many dispatches it made.
    [[nodiscard]] uint32_t Solve(GpuParticleBuffers& particles);

    /// @brief How many particles looked for others in the last step: for the tests.
    /// @note Waits for the GPU.
    [[nodiscard]] uint32_t ReadSearchedParticleCount(const GpuParticleBuffers& particles) const;

#pragma endregion

private:
    GpuDevice& _device;

    GpuPipeline _regionShader;

    GpuPipeline _gridShader;

    GpuPipeline _contactShader;

    GpuPipeline _contactVelocityShader;

    // What the contact shader leaves of each particle to the velocity shader: see ParticleMoved.glsl.
    GpuBuffer _movedBuffer;

    // The first particle of each slot of the grid.
    GpuBuffer _headBuffer;

    // See ParticleRegions.glsl. As many slots as the grid.
    GpuBuffer _regionBuffer;

    // What the region buffer holds before a group marks it.
    GpuBuffer _unmarkedRegionBuffer;

    uint32_t _slotCount{0};

    // Which of the two crowdings of each particle is of the last substep: see ParticlePairs.glsl.
    uint32_t _readCrowding{0};

    CollidingObjects _objects{};
};
