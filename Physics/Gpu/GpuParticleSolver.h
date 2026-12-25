#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Gpu/GpuColliders.h"
#include "Physics/Gpu/GpuConstraints.h"
#include "Physics/Gpu/GpuContacts.h"
#include "Physics/Gpu/GpuFixedMoves.h"
#include "Physics/Gpu/GpuParticleBuffers.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolverSettings.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

/**
 * \brief Simulates particles on the GPU as ParticleSolver does on the CPU. Their positions stay there, and are read
 *  back only when they are asked for. See Docs/Physics.md.
 */
class GpuParticleSolver {
public:
    /**
     * \brief Makes a solver with nothing to simulate.
     * \param device The GPU device. It outlives the solver.
     * \param spirvDirectory The directory of the compiled shaders.
     * \param settings How the particles are simulated.
     */
    GpuParticleSolver(GpuDevice& device, const std::filesystem::path& spirvDirectory, ParticleSolverSettings settings = {});

#pragma region Particles

    /**
     * \brief Adds an object: particles that are at rest where they are put.
     * \param positions Where the particles are, in the space of the solver. At least one.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, and 0 for a fixed particle. As many as the
     *  positions.
     * \param collision How the particles collide.
     * \return The places of the particles, in the order of the positions.
     */
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    /**
     * \brief Removes an object. Its places are used again for the next ones.
     * \param particles The places that AddParticles() gave to the object. No constraint is on them any more.
     */
    void RemoveParticles(ParticleRange particles);

#pragma endregion

#pragma region Constraints

    /**
     * \brief Adds constraints, which keep particles at a distance.
     * \param constraints The constraints. Their particles exist.
     * \return The places of the constraints, in the same order.
     */
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    /**
     * \brief Removes constraints. Their places are used again for the next ones.
     * \param constraints The places that AddDistanceConstraints() gave to the constraints.
     */
    void RemoveDistanceConstraints(ConstraintRange constraints);

#pragma endregion

#pragma region Colliders

    /**
     * \brief Replaces the planes. They are there at once: the particles that are then behind them are taken out, not
     *  thrown.
     * \param planes The planes, in the space of the solver. The particles stay on the side that the normals point to.
     */
    void SetPlanes(std::span<const Plane> planes);

    /**
     * \brief Sends a plane somewhere. It gets there during the next step, so that the particles it meets get its
     *  motion.
     * \param plane The index of the plane, in the order they were set.
     * \param target Where the plane goes, in the space of the solver. When it turns by a right angle or more it is
     *  there at once.
     */
    void MovePlane(uint32_t plane, const Plane& target);

    /**
     * \brief Replaces the solids. They are there at once: the particles that are then inside are taken out, not
     *  thrown.
     * \param solids The solids, in the space of the solver. The triangles of their meshes outlive the solver.
     */
    void SetSolids(std::span<const Solid> solids);

    /**
     * \brief Sends a solid somewhere. It gets there during the next step, so that the particles it meets get its
     *  motion.
     * \param solid The index of the solid, in the order they were set.
     * \param target Where the solid goes, in the space of the solver. When its shape is another one it changes at
     *  once.
     */
    void MoveSolid(uint32_t solid, const Solid& target);

#pragma endregion

    /**
     * \brief Simulates the particles for a time, without waiting for the GPU. What was sent somewhere is there at the
     *  end.
     * \param deltaSeconds The time that passes, in seconds. With 0, or without substeps, nothing moves, and the fixed
     *  particles that were sent somewhere have to be sent again.
     */
    void Step(float deltaSeconds);

#pragma region Moving particles

    /**
     * \brief Changes the velocity of a particle. It does nothing to a fixed one.
     * \param particle The index of the particle.
     * \param velocity The new velocity, in meters per second.
     */
    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    /**
     * \brief Sends a fixed particle somewhere. It gets there during the next step, so that what it holds is pulled at
     *  its velocity.
     * \param particle The index of the fixed particle, sent at most once before a step.
     * \param position Where the particle goes, in the space of the solver.
     */
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    /**
     * \brief Turns the particles of an object and moves them, with their velocities: a teleport of the whole object,
     *  not a motion.
     * \param particles The particles to teleport. The fixed ones are sent somewhere after this, not before.
     * \param pivot The point that the particles turn around, in the space of the solver.
     * \param rotation How the particles turn.
     * \param translation How far the particles go once they are turned, in meters.
     */
    void TeleportParticles(ParticleRange particles, glm::vec3 pivot, glm::quat rotation, glm::vec3 translation);

    /**
     * \brief Moves all the particles and the colliders, with the places they are sent to, e.g. when the origin of the
     *  solver changes. It waits for the GPU.
     * \param offset How far they go, in meters.
     */
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Reading back

    /**
     * \brief Reads where the particles are. It waits for the GPU if they moved since the last read.
     * \return The position of each place, also of the free ones, in the space of the solver. Valid until particles are
     *  added.
     */
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    /**
     * \brief Reads where the particles were before the last step. It waits for the GPU if there was a step since the
     *  last read.
     * \return The position of each place, also of the free ones, in the space of the solver. Valid until particles are
     *  added.
     */
    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    /**
     * \brief Reads how the particles move. It waits for the GPU.
     * \return The velocity of each place, also of the free ones, in meters per second.
     */
    [[nodiscard]] std::vector<glm::vec3> ReadVelocities() const;

    /**
     * \brief Reads how many particles looked for others to touch in the last step. It waits for the GPU.
     * \return The number of the particles.
     */
    [[nodiscard]] uint32_t ReadCandidateParticleCount() const;

    /**
     * \brief Tells how many times the positions were read back.
     * \return The number of the reads, of the previous positions too.
     */
    [[nodiscard]] uint32_t GetReadCount() const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells where the planes are now.
     * \return The planes, in the space of the solver, in the order they were set.
     */
    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    /**
     * \brief Tells where the solids are now.
     * \return The solids, in the space of the solver, in the order they were set.
     */
    [[nodiscard]] std::span<const Solid> GetSolids() const;

    /**
     * \brief Gives the buffer of the positions. After a step it may be another one: ask for it at every frame.
     * \return The position in xyz, in the space of the solver, and the inverse mass in w, for each place.
     */
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    /**
     * \brief Gives the buffer of the positions before the last step.
     * \return The position in xyz, in the space of the solver, and the inverse mass in w, for each place.
     */
    [[nodiscard]] const GpuBuffer& GetPreviousPositionBuffer() const;

    /**
     * \brief Gives the buffer of the velocities.
     * \return The velocity in xyz, in meters per second, and the radius in w, in meters, for each place.
     */
    [[nodiscard]] const GpuBuffer& GetVelocityBuffer() const;

    /**
     * \brief Gives the constraints for who draws them. If they changed since the last time they are sent to the GPU
     *  now.
     * \return A buffer with what GetDistanceConstraints() returns.
     */
    [[nodiscard]] const GpuBuffer& GetDrawnConstraintBuffer();

    /**
     * \brief Tells how large the particles are.
     * \return The radius of each place, in meters, 0 for the ones that do not collide and the free ones. Valid until
     *  particles are added.
     */
    [[nodiscard]] std::span<const float> GetRadii() const;

    /**
     * \brief Tells how much the particles move when they are pushed.
     * \return 1 / the mass of each place, in 1/kg, 0 for the fixed particles and the free places. Valid until
     *  particles are added.
     */
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    /**
     * \brief Tells which constraints there are.
     * \return The constraint of each place. In a free place there is one that does nothing. Valid until constraints
     *  are added.
     */
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const;

    /**
     * \brief Tells how many colors the constraints have: a step costs more with more of them. See ColoredConstraints.
     * \return One more than the largest color of a constraint, 0 when no constraint has one.
     */
    [[nodiscard]] uint32_t GetConstraintColorCount() const;

    /**
     * \brief Tells how many places for particles there are.
     * \return The number of the places, used and free.
     */
    [[nodiscard]] std::size_t GetParticleCount() const;

    /**
     * \brief Tells how the particles are simulated.
     * \return The settings.
     */
    [[nodiscard]] const ParticleSolverSettings& GetSettings() const;

    /**
     * \brief Tells how many dispatches the solver made since the last step began.
     * \return The number of the dispatches.
     */
    [[nodiscard]] uint32_t GetDispatchCount() const;

    /**
     * \brief Tells whether any two particles can touch each other. When they cannot, a step costs less.
     * \return Whether there are two that collide with each other, wherever they are.
     */
    [[nodiscard]] bool CanParticlesTouch() const;

#pragma endregion

    /**
     * \brief Changes how the particles are simulated, from the next step on.
     * \param settings The new settings.
     */
    void SetSettings(ParticleSolverSettings settings);

private:
    // Sends what the shaders of the step read, and finds which particles look for others.
    void _beginStep(float deltaSeconds);

    // progress: how much of the step is done at the end of the substep.
    void _runSubstep(float progress);

    // Runs the compute shader in use once for each of count elements.
    void _dispatch(uint32_t count);

    // Binds the buffers of the parts, as the shaders of a substep find them.
    void _bind() const;

    GpuDevice& _device;

    ParticleSolverSettings _settings{};

    GpuParticleBuffers _particles;

    GpuConstraints _constraints;

    GpuColliders _colliders;

    GpuContacts _contacts;

    GpuFixedMoves _fixedMoves;

    GpuPipeline _teleportPipeline;

    GpuPipeline _integratePipeline;

    GpuPipeline _velocityPipeline;

    // A GpuStepUniforms.
    GpuBuffer _stepBuffer;

    uint32_t _nextGroup{1};

    // The used places of _particles.
    RangeAllocator _particleRanges{};

    uint32_t _dispatchCount{};
};
