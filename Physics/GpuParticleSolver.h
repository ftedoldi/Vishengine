#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/ColoredConstraints.h"
#include "Physics/MovingPlanes.h"
#include "Physics/ParticleRange.h"
#include "Physics/ParticleSolver.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

// The ParticleSolver on the GPU, for the particles that touch no other particle: the ropes and the cloths. The same substeps, in
// compute shaders, with the particles and the constraints in buffers of the GPU:
// 1. the fixed particles that are being moved go a part of their way, and the others move freely (ParticleIntegrate.glsl);
// 2. the distance constraints are solved, a dispatch for each color: the ones of a color move different particles, so they are
//    solved all at once (ParticleConstraints.glsl). The ones of the serial color, a dispatch each;
// 3. the planes push the particles back above them, and the velocities become what the particles did (ParticleVelocities.glsl).
// So a step is as many dispatches as substeps x (colors + 2), however many the objects are: measured, 0.46 ms for 240,000 constraints
// that take 19 ms on a thread of the CPU, and 0.32 ms for a single cloth of 441 particles, which takes 0.18 there.
//
// Not here yet: the contacts between particles. A particle of this solver goes through the others, of this and of the other solver.
//
// The interface is the one of ParticleSolver, so that who uses the two can do it the same way. What differs: the positions are on the
// GPU, and reading them (ReadPositions) waits for it.
// It needs an OpenGL 4.6 context from when it is made to when it is destroyed.
class GpuParticleSolver {
public:
    // shadersDirectory: where its compute shaders are.
    explicit GpuParticleSolver(const std::filesystem::path& shadersDirectory, ParticleSolverSettings settings = {});

    ~GpuParticleSolver();

    GpuParticleSolver(const GpuParticleSolver&) = delete("owns OpenGL buffers");
    GpuParticleSolver& operator=(const GpuParticleSolver&) = delete("owns OpenGL buffers");
    GpuParticleSolver(GpuParticleSolver&&) = delete("owns OpenGL buffers");
    GpuParticleSolver& operator=(GpuParticleSolver&&) = delete("owns OpenGL buffers");

    // Adds contiguous particles: an object. inverseMasses: 1 / mass in kilograms, or 0 for a fixed particle. collision: the radius the
    // planes keep them at; they do not collide with each other.
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    // The particles become fixed and still, and their place is given to the next ones. Remove their constraints first.
    void RemoveParticles(ParticleRange particles);

    // The particles must exist.
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    void RemoveDistanceConstraints(ConstraintRange constraints);

    // As the ones of ParticleSolver.
    void SetPlanes(std::span<const Plane> planes);

    void MovePlane(uint32_t plane, const Plane& target);

    [[nodiscard]] std::span<const Plane> GetPlanes() const { return _planes.Get(); }

    // Advances the simulation by deltaSeconds. It does not wait for the GPU.
    void Step(float deltaSeconds);

    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    // Moves a fixed particle to position during the next step, a part in each substep: what it holds is pulled as by a real motion.
    // Once for each particle before a step.
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    // Moves all the particles and the planes by offset, e.g. when the origin of the solver changes: nothing moves for them.
    void Translate(glm::vec3 offset);

    // Where the particles are, read back from the GPU if a step moved them since the last time: it waits for the GPU to get there.
    // Also of the free places.
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    // Where they were before the last step, read back as ReadPositions() does: what is drawn is between the two.
    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    // The names of the OpenGL buffers that hold where the particles are, and where they were before the last step: a vec4 for each
    // (xyz, and its inverse mass). For who draws the particles without bringing them to the CPU. They change when particles are
    // added: ask again at every frame. 0 before the first particles.
    [[nodiscard]] GLuint GetPositionBuffer() const { return _positionBuffer; }

    [[nodiscard]] GLuint GetPreviousPositionBuffer() const { return _previousPositionBuffer; }

    // Always read back: for the tests.
    [[nodiscard]] std::vector<glm::vec3> ReadVelocities() const;

    // 0 for the particles that the planes do not stop, and for the free places.
    [[nodiscard]] std::span<const float> GetRadii() const { return _radii; }

    // 0 for the fixed particles, and for the free places.
    [[nodiscard]] std::span<const float> GetInverseMasses() const { return _inverseMasses; }

    // Also the free places, which hold constraints of a particle with itself, that do nothing.
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const { return _constraints.Get(); }

    [[nodiscard]] uint32_t GetConstraintColorCount() const { return _constraints.GetColorCount(); }

    // Places for particles, used and free.
    [[nodiscard]] std::size_t GetParticleCount() const { return _positions.size(); }

    [[nodiscard]] const ParticleSolverSettings& GetSettings() const { return _settings; }

    void SetSettings(const ParticleSolverSettings settings) { _settings = settings; }

    // How many compute shaders the last step ran: see the class comment.
    [[nodiscard]] uint32_t GetDispatchCount() const { return _dispatchCount; }

    // How many times positions were read back from the GPU (ReadPositions, ReadPreviousPositions), each of which waited for it.
    [[nodiscard]] uint32_t GetReadCount() const { return _readCount; }

private:
    // A fixed particle on its way during the next step, as ParticleAnchors.glsl reads it.
    struct FixedMove {
        glm::vec3 Start{};
        uint32_t Particle{};
        glm::vec3 Target{};
        float Padding{};
    };

    // Makes the buffers of the particles larger: the new places are still, fixed particles.
    void _growParticles(uint32_t capacity);

    // Sends the particles of a range: where the mirror says they are, still.
    void _uploadParticles(ParticleRange particles);

    void _uploadPlanes();

    // Runs the compute shader in use on count elements.
    void _dispatch(uint32_t count);

    ParticleSolverSettings _settings{};

    Shader _anchorShader;

    Shader _integrateShader;

    Shader _constraintShader;

    Shader _velocityShader;

    // The particles, an element of each for each of them. Positions: xyz and the inverse mass. Velocities: xyz and the radius.
    // Corrections: how much the constraints moved each in the current substep.
    GLuint _positionBuffer{};

    // The positions before the last step.
    GLuint _previousPositionBuffer{};

    GLuint _velocityBuffer{};

    GLuint _correctionBuffer{};

    // The constraints sorted by color, sent again when any is added or removed.
    GLuint _constraintBuffer{};

    // The fixed particles to move in the next step.
    GLuint _fixedMoveBuffer{};

    // Where the planes are in the current substep, and how fast they go.
    GLuint _planeBuffer{};

    // What the CPU knows of the particles. The positions of the fixed ones are always where they are; of the others, where they were
    // when they were last read back.
    std::vector<glm::vec3> _positions{};

    std::vector<float> _inverseMasses{};

    std::vector<float> _radii{};

    // Whether a step moved the particles since _positions was read.
    bool _arePositionsStale{false};

    // The same for the positions before the last step.
    std::vector<glm::vec3> _previousPositions{};

    bool _arePreviousPositionsStale{false};

    uint32_t _readCount{0};

    std::vector<FixedMove> _fixedMoves{};

    ColoredConstraints _constraints{};

    MovingPlanes _planes{};

    // Which places are used, in the buffers of the particles.
    RangeAllocator _particleRanges{};

    uint32_t _dispatchCount{};

    // Scratch memory for what is sent and read back, kept from call to call.
    std::vector<glm::vec4> _transfer{};
};
