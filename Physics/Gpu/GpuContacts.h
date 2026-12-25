#pragma once

#include "Physics/Contacts/CollidingObjects.h"
#include "Physics/Gpu/GpuParticleBuffers.h"
#include "Physics/Gpu/GpuParticleMirror.h"
#include "Physics/Gpu/GpuStepUniforms.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <cstdint>
#include <filesystem>

/**
 * \brief The contacts of the particles of a solver on the GPU: which ones have something to touch in a step, and how
 *  they are pushed apart in a substep. See Docs/Physics.md.
 */
class GpuContacts {
public:
    /**
     * \brief Makes it for a solver without particles.
     * \param device The GPU device. It outlives the contacts.
     * \param spirvDirectory The directory of the compiled shaders.
     */
    GpuContacts(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Objects

    /**
     * \brief Makes room for the contacts of a number of particles.
     * \param capacity How many places for particles there are.
     */
    void Grow(uint32_t capacity);

    /**
     * \brief Takes note that an object was added.
     * \param collision How the particles of the object collide.
     * \param particleCount How many particles the object has.
     */
    void OnAdded(ParticleCollision collision, uint32_t particleCount);

    /**
     * \brief Takes note that an object was removed.
     * \param collision How the particles of the object collide, the same as when it was added.
     * \param particleCount How many particles the object has.
     */
    void OnRemoved(ParticleCollision collision, uint32_t particleCount);

    /**
     * \brief Tells whether any two particles can touch each other. When they cannot, a step does not need
     *  PrepareStep(), FindCandidates() and Solve().
     * \return Whether there are two that collide with each other, wherever they are.
     */
    [[nodiscard]] bool CanParticlesTouch() const;

#pragma endregion

#pragma region Steps

    /**
     * \brief Finds what the shaders need to know for the contacts of the next step. It is for when particles can touch
     *  each other.
     * \param particles What the CPU knows of the particles.
     * \return The sizes, to send with the other values of the step.
     */
    [[nodiscard]] ContactStepSizes PrepareStep(const GpuParticleMirror& particles);

    /**
     * \brief Lets the shaders of a step find what the contacts are looked for in.
     */
    void Bind() const;

    /**
     * \brief Finds which particles have something to touch in the step that begins. The constraints have to be bound
     *  again after it.
     * \param particleCount How many places for particles there are, used and free.
     * \return How many dispatches it made.
     */
    [[nodiscard]] uint32_t FindCandidates(uint32_t particleCount);

    /**
     * \brief Ends a substep: takes the particles out of each other and of the colliders, and finds their velocities.
     *  The constraints and the fixed moves have to be bound again after it.
     * \param particles The particles, as the constraints left them. Their positions are in another buffer afterwards.
     * \return How many dispatches it made.
     */
    [[nodiscard]] uint32_t Solve(GpuParticleBuffers& particles);

    /**
     * \brief Reads how many particles looked for others to touch in the last step. It waits for the GPU.
     * \param particles The particles of the solver.
     * \return The number of the particles.
     */
    [[nodiscard]] uint32_t ReadCandidateParticleCount(const GpuParticleBuffers& particles) const;

#pragma endregion

private:
    GpuDevice& _device;

    GpuPipeline _regionPipeline;

    GpuPipeline _gridPipeline;

    GpuPipeline _contactPipeline;

    GpuPipeline _contactVelocityPipeline;

    // What the contact shader leaves of each particle to the velocity shader: see ParticleMoved.glsl.
    GpuBuffer _movedBuffer;

    // The first particle of each slot of the grid.
    GpuBuffer _headBuffer;

    // See ParticleRegions.glsl. As many slots as the grid.
    GpuBuffer _regionBuffer;

    // What the region buffer holds before a group marks it.
    GpuBuffer _unmarkedRegionBuffer;

    uint32_t _slotCount{0};

    // Which of the two averaging divisors of each particle is of the last substep: see ParticlePairs.glsl.
    uint32_t _readDivisor{0};

    CollidingObjects _objects{};
};
