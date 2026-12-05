#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Constraints/ColoredConstraints.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>
#include <glm/gtc/quaternion.hpp>

#include <utility>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

// The ParticleSolver on the GPU, in compute shaders. Needs an OpenGL 4.6 context for its whole life. See Docs/Physics.md.
class GpuParticleSolver {
public:
    // shadersDirectory: where its compute shaders are.
    explicit GpuParticleSolver(const std::filesystem::path& shadersDirectory, ParticleSolverSettings settings = {});

    ~GpuParticleSolver();

    GpuParticleSolver(const GpuParticleSolver&) = delete("owns OpenGL buffers");

    GpuParticleSolver& operator=(const GpuParticleSolver&) = delete("owns OpenGL buffers");

    GpuParticleSolver(GpuParticleSolver&&) = delete("owns OpenGL buffers");

    GpuParticleSolver& operator=(GpuParticleSolver&&) = delete("owns OpenGL buffers");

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
    [[nodiscard]] GLuint GetPositionBuffer() const;

    [[nodiscard]] GLuint GetPreviousPositionBuffer() const;

    // A vec4 for each particle: xyz and the radius.
    [[nodiscard]] GLuint GetVelocityBuffer() const;

    // All the constraints, as GetDistanceConstraints(). Sent now if they changed.
    [[nodiscard]] GLuint GetDrawnConstraintBuffer();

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

    // The new places are still, fixed particles.
    void _growParticles(uint32_t capacity);

    void _uploadParticles(ParticleRange particles);

    void _uploadColliders();

    // Sends the mesh the first time it is asked for.
    [[nodiscard]] uint32_t _findMeshRoot(const TriangleBvh& shape);

    void _dispatch(uint32_t count);

    void _solveContacts(uint32_t particleCount);

    void _findSearchingParticles(uint32_t particleCount);

    void _findLargestSizes();

    ParticleSolverSettings _settings{};

    Shader _carryShader;

    Shader _anchorShader;

    Shader _integrateShader;

    Shader _constraintShader;

    Shader _velocityShader;

    Shader _regionShader;

    Shader _gridShader;

    Shader _contactShader;

    Shader _contactVelocityShader;

    StepUniforms _stepUniforms{};

    GLuint _stepBuffer{};

    GLuint _positionBuffer{};

    GLuint _previousPositionBuffer{};

    GLuint _velocityBuffer{};

    GLuint _correctionBuffer{};

    // Swapped with _positionBuffer by the contacts.
    GLuint _contactPositionBuffer{};

    GLuint _movedBuffer{};

    GLuint _linkBuffer{};

    GLuint _headBuffer{};

    GLuint _regionBuffer{};

    uint32_t _slotCount{0};

    uint32_t _readCrowding{0};

    // Sorted by color.
    GLuint _constraintBuffer{};

    // In their places, for drawing.
    GLuint _drawnConstraintBuffer{};

    bool _areDrawnConstraintsStale{true};

    GLuint _fixedMoveBuffer{};

    GLuint _colliderBuffer{};

    std::vector<glm::vec4> _meshNodes{};

    std::vector<glm::vec4> _meshVertices{};

    GLuint _meshNodeBuffer{};

    GLuint _meshVertexBuffer{};

    GLuint _meshNodeTexture{};

    GLuint _meshVertexTexture{};

    std::vector<std::pair<const TriangleBvh*, uint32_t>> _meshRoots{};

    // The CPU mirror. The free particles: where they were last read back.
    std::vector<glm::vec3> _positions{};

    std::vector<float> _inverseMasses{};

    std::vector<float> _radii{};

    // 0: collides with everything.
    std::vector<uint32_t> _groups{};

    uint32_t _nextGroup{1};

    uint32_t _looseCollidingCount{0};

    uint32_t _collidingObjectCount{0};

    uint32_t _selfObjectCount{0};

    std::vector<float> _selfDistances{};

    float _largestRadius{0.f};

    float _largestSelfDistance{0.f};

    bool _areLargestSizesStale{false};

    bool _arePositionsStale{false};

    std::vector<glm::vec3> _previousPositions{};

    bool _arePreviousPositionsStale{false};

    uint32_t _readCount{0};

    std::vector<FixedMove> _fixedMoves{};

    ColoredConstraints _constraints{};

    MovingPlanes _planes{};

    MovingSolids _solids{};

    RangeAllocator _particleRanges{};

    uint32_t _dispatchCount{};

    // Scratch memory kept from call to call.
    std::vector<glm::vec4> _transfer{};

    std::vector<uint32_t> _linkTransfer{};
};
