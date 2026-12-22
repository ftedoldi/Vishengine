#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/Gpu/GpuColliders.h"
#include "Physics/Gpu/GpuConstraints.h"
#include "Physics/Gpu/GpuContacts.h"
#include "Physics/Gpu/GpuParticleBuffers.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

class GpuDevice;

// The ParticleSolver on the GPU, in compute shaders: it runs the substeps on its parts. Needs the device for its whole life.
// See Docs/Physics.md.
class GpuParticleSolver {
public:
    // spirvDirectory: where its compute shaders are.
    GpuParticleSolver(GpuDevice& device, const std::filesystem::path& spirvDirectory, ParticleSolverSettings settings = {});

#pragma region Particles

    // Adds an object: contiguous particles. inverseMasses: 1 / kilograms, 0 for a fixed particle.
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    // Remove their constraints first. Their places are reused.
    void RemoveParticles(ParticleRange particles);

#pragma endregion

#pragma region Constraints

    // The particles must exist.
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    void RemoveDistanceConstraints(ConstraintRange constraints);

#pragma endregion

#pragma region Colliders

    void SetPlanes(std::span<const Plane> planes);

    void MovePlane(uint32_t plane, const Plane& target);

    void SetSolids(std::span<const Solid> solids);

    void MoveSolid(uint32_t solid, const Solid& target);

#pragma endregion

    // Does not wait for the GPU.
    void Step(float deltaSeconds);

#pragma region Moving particles

    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    // Once for each particle before a step.
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    // A teleport of the whole object. Before MoveFixedParticle() for its fixed particles.
    void CarryParticles(ParticleRange particles, glm::vec3 pivot, glm::quat rotation, glm::vec3 translation);

    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Reading back

    // Waits for the GPU if a step moved them since the last read. Also of the free places.
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    // Before the last step.
    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    // For the tests: always waits.
    [[nodiscard]] std::vector<glm::vec3> ReadVelocities() const;

    // For the tests: always waits.
    [[nodiscard]] uint32_t ReadSearchedParticleCount() const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    [[nodiscard]] std::span<const Solid> GetSolids() const;

    // A vec4 for each particle: xyz and the inverse mass. Changes at any step: ask at every frame. 0 before the first particles.
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    [[nodiscard]] const GpuBuffer& GetPreviousPositionBuffer() const;

    // A vec4 for each particle: xyz and the radius.
    [[nodiscard]] const GpuBuffer& GetVelocityBuffer() const;

    // All the constraints, as GetDistanceConstraints(). Sent now if they changed.
    [[nodiscard]] const GpuBuffer& GetDrawnConstraintBuffer();

    [[nodiscard]] std::span<const float> GetRadii() const;

    // 0 for the fixed particles.
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    // Also of the free places.
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const;

    [[nodiscard]] uint32_t GetConstraintColorCount() const;

    // Used and free places.
    [[nodiscard]] std::size_t GetParticleCount() const;

    [[nodiscard]] const ParticleSolverSettings& GetSettings() const;

    // Of the last step.
    [[nodiscard]] uint32_t GetDispatchCount() const;

    [[nodiscard]] bool CanParticlesTouch() const;

    // How many times the positions were read back.
    [[nodiscard]] uint32_t GetReadCount() const;

#pragma endregion

    void SetSettings(ParticleSolverSettings settings);

private:
    // As ParticleAnchors.glsl reads it.
    struct FixedMove {
        glm::vec3 Start{};
        uint32_t Particle{};
        glm::vec3 Target{};
        float Padding{};
    };

    // As the Step block of ParticleStep.glsl (std140), sent once in a step.
    struct StepUniforms {
        glm::vec3 Gravity{};
        float SubstepSeconds{};
        uint32_t ParticleCount{};
        uint32_t MoveCount{};
        uint32_t PlaneCount{};
        uint32_t SolidCount{};
        float InverseSubstepSquared{};
        float Allowance{};
        float RestingSpeed{};
        float Restitution{};
        float Friction{};
        float LeavingLimit{};
        float InverseCellSize{};
        uint32_t SlotMask{};
        float LargestRadius{};
        float InverseRegionSize{};
        float StepSeconds{};
        float StepSlack{};
    };

    void _dispatch(uint32_t count);

    // Binds the buffers of the parts, as the shaders of a substep find them.
    void _bind() const;

    GpuDevice& _device;

    ParticleSolverSettings _settings{};

    GpuParticleBuffers _particles;

    GpuConstraints _constraints;

    GpuColliders _colliders;

    GpuContacts _contacts;

    GpuPipeline _carryShader;

    GpuPipeline _anchorShader;

    GpuPipeline _integrateShader;

    GpuPipeline _velocityShader;

    StepUniforms _stepUniforms{};

    GpuBuffer _stepBuffer;

    std::vector<FixedMove> _fixedMoves{};

    GpuBuffer _fixedMoveBuffer;

    uint32_t _nextGroup{1};

    // The used places of _particles.
    RangeAllocator _particleRanges{};

    uint32_t _dispatchCount{};
};
