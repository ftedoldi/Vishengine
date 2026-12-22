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
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolver.h"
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

/// @brief The ParticleSolver on the GPU: the same simulation, whose positions are read back only when they are asked for. See Docs/Physics.md.
class GpuParticleSolver {
public:
    /// @param device It outlives the solver.
    /// @param spirvDirectory Where the compiled shaders are.
    GpuParticleSolver(GpuDevice& device, const std::filesystem::path& spirvDirectory, ParticleSolverSettings settings = {});

#pragma region Particles

    /// @brief Adds an object: contiguous particles.
    /// @param inverseMasses 1 / kilograms, 0 for a fixed particle.
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    /// @brief Their places are used again.
    /// @pre No constraint is on them any more.
    void RemoveParticles(ParticleRange particles);

#pragma endregion

#pragma region Constraints

    /// @pre The particles exist.
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    void RemoveDistanceConstraints(ConstraintRange constraints);

#pragma endregion

#pragma region Colliders

    /// @brief The particles stay on the side the normals point to. Put there at once.
    void SetPlanes(std::span<const Plane> planes);

    /// @brief Goes to target during the next step, so the particles it meets get its motion.
    void MovePlane(uint32_t plane, const Plane& target);

    /// @brief Put there at once.
    void SetSolids(std::span<const Solid> solids);

    /// @brief Goes to target during the next step, so the particles it meets get its motion.
    void MoveSolid(uint32_t solid, const Solid& target);

#pragma endregion

    /// @brief Records the step, without waiting for the GPU.
    void Step(float deltaSeconds);

#pragma region Moving particles

    /// @brief Does nothing to a fixed particle.
    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    /// @brief A fixed particle goes to position during the next step: what it holds is pulled at its velocity.
    /// @pre At most once for each particle before a step.
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    /// @brief Turns them around pivot and moves them, with their velocities: a teleport of the whole object, not a motion.
    /// @pre MoveFixedParticle() was not called yet for any of them.
    void CarryParticles(ParticleRange particles, glm::vec3 pivot, glm::quat rotation, glm::vec3 translation);

    /// @brief Moves everything, e.g. when the origin of the solver changes.
    /// @note Waits for the GPU.
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Reading back

    /// @brief Also of the free places.
    /// @note Waits for the GPU if a step moved them since the last read.
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    /// @brief Where they were before the last step.
    /// @note Waits for the GPU if a step moved them since the last read.
    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    /// @note Waits for the GPU.
    [[nodiscard]] std::vector<glm::vec3> ReadVelocities() const;

    /// @brief How many particles looked for others to touch in the last step.
    /// @note Waits for the GPU.
    [[nodiscard]] uint32_t ReadSearchedParticleCount() const;

    /// @brief How many times the positions were read back.
    [[nodiscard]] uint32_t GetReadCount() const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    [[nodiscard]] std::span<const Solid> GetSolids() const;

    /// @brief A vec4 for each particle: the position and the inverse mass. Another buffer after a step: ask for it at every frame.
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    /// @brief A vec4 for each particle: the position before the last step and the inverse mass.
    [[nodiscard]] const GpuBuffer& GetPreviousPositionBuffer() const;

    /// @brief A vec4 for each particle: the velocity and the radius.
    [[nodiscard]] const GpuBuffer& GetVelocityBuffer() const;

    /// @brief What GetDistanceConstraints() returns, for drawing.
    [[nodiscard]] const GpuBuffer& GetDrawnConstraintBuffer();

    [[nodiscard]] std::span<const float> GetRadii() const;

    /// @brief 0 for the fixed particles.
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    /// @brief Also of the free places.
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const;

    /// @brief How many colors the constraints are solved in, one after the other. See ColoredConstraints.
    [[nodiscard]] uint32_t GetConstraintColorCount() const;

    /// @brief Used and free places.
    [[nodiscard]] std::size_t GetParticleCount() const;

    [[nodiscard]] const ParticleSolverSettings& GetSettings() const;

    /// @brief How many compute shaders the last step ran.
    [[nodiscard]] uint32_t GetDispatchCount() const;

    [[nodiscard]] bool CanParticlesTouch() const;

#pragma endregion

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

    GpuPipeline _carryShader;

    GpuPipeline _integrateShader;

    GpuPipeline _velocityShader;

    // A GpuStepUniforms.
    GpuBuffer _stepBuffer;

    uint32_t _nextGroup{1};

    // The used places of _particles.
    RangeAllocator _particleRanges{};

    uint32_t _dispatchCount{};
};
