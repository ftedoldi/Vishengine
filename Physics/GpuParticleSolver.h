#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/ColoredConstraints.h"
#include "Physics/MovingPlanes.h"
#include "Physics/MovingSolids.h"
#include "Physics/ParticleRange.h"
#include "Physics/ParticleSolver.h"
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

// The ParticleSolver on the GPU. The same substeps, in compute shaders, with the particles and the constraints in buffers of the GPU:
// 1. the fixed particles that are being moved go a part of their way, and the others move freely (ParticleIntegrate.glsl);
// 2. the distance constraints are solved, a dispatch for each color: the ones of a color move different particles, so they are
//    solved all at once (ParticleConstraints.glsl). The ones of the serial color, a dispatch each;
// 3. the planes and the solids push the particles out of them, and the velocities become what the particles did
//    (ParticleVelocities.glsl, ParticleColliders.glsl).
// So a step is as many dispatches as substeps x (colors + 2), however many the objects are: measured, 0.46 ms for 240,000 constraints
// that take 19 ms on a thread of the CPU, and 0.32 ms for a single cloth of 441 particles, which takes 0.18 there.
//
// The contacts between particles, when any two of them can touch (two objects that collide, or particles that collide with
// everything), take the place of step 3, with two more dispatches in each substep:
// 3a. the particles that collide are put in a grid, where each finds the ones near it (ParticleGrid.glsl, ParticleCells.glsl);
// 3b. each particle is pushed out of the ones it overlaps, then out of the planes, and its velocity becomes what it did
//     (ParticleContacts.glsl);
// 3c. the contacts set the speeds along their normals, as the restitution says (ParticleContactVelocities.glsl).
// And two dispatches in each step, when there are objects that collide: which of their particles have something else to touch
// in the step, where they are going (ParticleRegions.glsl). The others, as the ones of a cloth with nothing near it, are not put
// in the grid and look for nothing: measured, 1000 cloths of 441 particles that lie apart take 5.2 ms, 12.5 when all of their
// particles look, and 3.4 when the cloths do not collide at all.
// Measured, spheres in a pile: 64,000 take 8 ms a step, against 131 on the CPU; 1000 take 2.2, against 1.4.
// Measured again on 2026-12-04, a block of spheres let go a little apart, which falls into a heap, at its slowest: 64,000 take
// 3.3 ms (51 ns each), 512,000 take 42 (81 ns), a million 156 (156 ns). Each costs more when they are many, up to three times:
// not the four of half a million measured before (243 ms), on a pile that is not written down. Of a step of half a million,
// making the grid is a twentieth, the contacts six tenths, and their velocities three: both look into 27 cells for each
// particle. Finding the slots of the cells by wrapping them around instead of hashing them, so that cells that are near are
// near in memory, is slower (49 ms for 42), as the heap is larger than what wraps. Not tried: the grid sorted by cell with the
// particles in that order, and a list of the particles near each, made once in a step (Green, Hoetzlein, Flex, Mueller).
// Since then the shader of the velocities goes through the particles that the one of the contacts found, which lists them
// (ParticleMoved.glsl), instead of looking into the cells again: 64,000 take 2.6 ms and 512,000 take 33, a fifth less. A million
// take as long as before: in a heap that tall the spheres at the bottom are pressed into more than the 16 that are listed, and
// are looked for again (134 ms when they are not, which is wrong).
// They are not solved as on the CPU, one after the other, each from what the ones before it left (Gauss-Seidel): here every
// particle is pushed at once, from where the others were before any was (Jacobi), which is what many invocations can do without
// waiting for each other. A particle between several others would then be pushed by each as if it was the only one, and go too
// far: so a contact pushes by 1 / the most contacts that either of its two particles had in the substep before. The same for the
// two, so that what one gets the other gives: the momentum does not change. The price: a particle that lands on a pile is stopped
// over a few substeps, not in one, and a pile is softer than on the CPU.
// What else is not as on the CPU: the contacts are looked for where the particles are in each substep, not along their way during
// the step. Two particles that go through each other in a substep (faster than their size in it: 120 m/s for spheres of 10 cm
// with 10 substeps) miss each other.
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

    // Adds contiguous particles: an object. inverseMasses: 1 / mass in kilograms, or 0 for a fixed particle.
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    // The particles become fixed and still, and their place is given to the next ones. Remove their constraints first.
    // particles: what AddParticles() returned, the whole object.
    void RemoveParticles(ParticleRange particles);

    // The particles must exist.
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    void RemoveDistanceConstraints(ConstraintRange constraints);

    // As the ones of ParticleSolver.
    void SetPlanes(std::span<const Plane> planes);

    void MovePlane(uint32_t plane, const Plane& target);

    [[nodiscard]] std::span<const Plane> GetPlanes() const { return _planes.Get(); }

    // As the ones of ParticleSolver.
    void SetSolids(std::span<const Solid> solids);

    void MoveSolid(uint32_t solid, const Solid& target);

    [[nodiscard]] std::span<const Solid> GetSolids() const { return _solids.Get(); }

    // Advances the simulation by deltaSeconds. It does not wait for the GPU.
    void Step(float deltaSeconds);

    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    // Moves a fixed particle to position during the next step, a part in each substep: what it holds is pulled as by a real motion.
    // Once for each particle before a step.
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    // Moves the particles as a whole: turned by rotation around pivot, then moved by translation, and their velocities turned
    // with them. Not a motion: nothing is pushed, pulled or met on the way, and the particles keep the shape and the velocities
    // they had, seen by who is carried with them. For an object whose entity jumps, or goes faster than the object can follow: as
    // the teleport of the cloths of NvCloth and of Unreal ("transform positions and velocities and thus keep the simulation
    // state, just translate it to a new pose").
    // Before MoveFixedParticle() for the fixed ones among them, in a step.
    void CarryParticles(ParticleRange particles, glm::vec3 pivot, glm::quat rotation, glm::vec3 translation);

    // Moves all the particles and the planes by offset, e.g. when the origin of the solver changes: nothing moves for them.
    void Translate(glm::vec3 offset);

    // Where the particles are, read back from the GPU if a step moved them since the last time: it waits for the GPU to get there.
    // Also of the free places.
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    // Where they were before the last step, read back as ReadPositions() does: what is drawn is between the two.
    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    // The names of the OpenGL buffers that hold where the particles are, and where they were before the last step: a vec4 for each
    // (xyz, and its inverse mass). For who draws the particles without bringing them to the CPU. They change when particles are
    // added, and at any step: ask again at every frame. 0 before the first particles.
    [[nodiscard]] GLuint GetPositionBuffer() const { return _positionBuffer; }

    [[nodiscard]] GLuint GetPreviousPositionBuffer() const { return _previousPositionBuffer; }

    // The name of the OpenGL buffer that holds the velocity of each particle, and in w its radius: for who draws the ones that
    // collide. As the two above.
    [[nodiscard]] GLuint GetVelocityBuffer() const { return _velocityBuffer; }

    // The name of an OpenGL buffer that holds all the distance constraints, as GetDistanceConstraints(): for who draws them. Sent
    // now, if they changed since the last time it was asked for.
    [[nodiscard]] GLuint GetDrawnConstraintBuffer();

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

    // Whether any two particles can touch each other: the steps then look for the contacts between particles.
    [[nodiscard]] bool CanParticlesTouch() const;

    // How many particles the last step looked for the contacts of: the ones that collide with everything, and the ones of the
    // objects that had something else to touch. Always read back: for the tests.
    [[nodiscard]] uint32_t ReadSearchedParticleCount() const;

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

    // Sends where the planes and the solids are in the current substep, and how they move.
    void _uploadColliders();

    // The first node of the tree of a mesh among the ones of all the meshes, on the GPU: sent there the first time it is asked for.
    [[nodiscard]] uint32_t _findMeshRoot(const TriangleBvh& shape);

    // Runs the compute shader in use on count elements.
    void _dispatch(uint32_t count);

    // The end of a substep when particles can touch each other: steps 3a, 3b and 3c of the class comment.
    void _solveContacts(uint32_t particleCount);

    // Marks the particles of the objects that have something else to touch in a step of deltaSeconds.
    void _findSearchingParticles(uint32_t particleCount, float deltaSeconds, float largestRadius);

    // Finds again the largest radius and the largest distance at which particles are kept out of their object, if what had them
    // has gone.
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

    // The particles, an element of each for each of them. Positions: xyz and the inverse mass. Velocities: xyz and the radius.
    // Corrections: how much the constraints moved each in the current substep.
    GLuint _positionBuffer{};

    // The positions before the last step.
    GLuint _previousPositionBuffer{};

    GLuint _velocityBuffer{};

    GLuint _correctionBuffer{};

    // Where the contacts between particles write the positions, which then becomes _positionBuffer, and that one this.
    GLuint _contactPositionBuffer{};

    // What the first shader of the contacts leaves of each particle to the second: see MovedParticle there.
    GLuint _movedBuffer{};

    // Eight numbers for each particle: its group, and what the grid and the contacts keep of it. See ParticleCells.glsl.
    GLuint _linkBuffer{};

    // The table of the grid: the first particle of each slot.
    GLuint _headBuffer{};

    // The table of the regions: see ParticleRegions.glsl. As many slots as the grid.
    GLuint _regionBuffer{};

    uint32_t _slotCount{0};

    // Which of the two crowdings of the contacts of each particle is the one of the last substep: see ParticlePairs.glsl.
    uint32_t _readCrowding{0};

    // The constraints sorted by color, sent again when any is added or removed.
    GLuint _constraintBuffer{};

    // All the constraints, in their places, for who draws them: the buffer above has the ones that move something, sorted by color.
    GLuint _drawnConstraintBuffer{};

    bool _areDrawnConstraintsStale{true};

    // The fixed particles to move in the next step.
    GLuint _fixedMoveBuffer{};

    // Where the planes and the solids are in the current substep, and how they move: see ParticleColliders.glsl.
    GLuint _colliderBuffer{};

    // The trees of the meshes of the solids, one after the other, as the shaders read them (ParticleColliders.glsl): the nodes, two
    // vec4 each, and the corners of the triangles, with the buffers and the buffer textures they are in. A mesh stays there once
    // it is sent: until the solver goes.
    std::vector<glm::vec4> _meshNodes{};

    std::vector<glm::vec4> _meshVertices{};

    GLuint _meshNodeBuffer{};

    GLuint _meshVertexBuffer{};

    GLuint _meshNodeTexture{};

    GLuint _meshVertexTexture{};

    // Where the tree of each mesh that was sent begins.
    std::vector<std::pair<const TriangleBvh*, uint32_t>> _meshRoots{};

    // What the CPU knows of the particles. The positions of the fixed ones are always where they are; of the others, where they were
    // when they were last read back.
    std::vector<glm::vec3> _positions{};

    std::vector<float> _inverseMasses{};

    std::vector<float> _radii{};

    // The particles of the same group do not collide with each other; 0 is no group: they collide with everything.
    std::vector<uint32_t> _groups{};

    uint32_t _nextGroup{1};

    // How many particles collide with everything, and how many objects collide with what is not theirs: what says whether any two
    // particles can touch.
    uint32_t _looseCollidingCount{0};

    uint32_t _collidingObjectCount{0};

    // How many objects are kept out of themselves: their particles can touch each other.
    uint32_t _selfObjectCount{0};

    // How far from the others of its object each particle is kept: 0 for the ones that are not.
    std::vector<float> _selfDistances{};

    // Of the particles that collide, and of the ones that are kept out of their object. Found again when what had them goes.
    float _largestRadius{0.f};

    float _largestSelfDistance{0.f};

    bool _areLargestSizesStale{false};

    // Whether a step moved the particles since _positions was read.
    bool _arePositionsStale{false};

    // The same for the positions before the last step.
    std::vector<glm::vec3> _previousPositions{};

    bool _arePreviousPositionsStale{false};

    uint32_t _readCount{0};

    std::vector<FixedMove> _fixedMoves{};

    ColoredConstraints _constraints{};

    MovingPlanes _planes{};

    MovingSolids _solids{};

    // Which places are used, in the buffers of the particles.
    RangeAllocator _particleRanges{};

    uint32_t _dispatchCount{};

    // Scratch memory for what is sent and read back, kept from call to call.
    std::vector<glm::vec4> _transfer{};

    std::vector<uint32_t> _linkTransfer{};
};
