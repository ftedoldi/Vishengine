#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/ParticleRange.h"
#include "Physics/SpatialHash.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

struct ParticleSolverSettings {
    glm::vec3 Gravity{0.f, -9.81f, 0.f};

    // In how many substeps a step is divided. More: stiffer constraints and a more accurate motion, at the cost of more work; the
    // compliance of the constraints means the same whatever the number.
    uint32_t Substeps{10};

    // How much of the speed of an impact is given back by a contact: 0 does not bounce, 1 bounces back as fast as it came.
    float Restitution{0.f};
};

// Keeps two particles at a distance: a rod, a spring, a segment of a rope or a thread of a cloth.
struct DistanceConstraint {
    uint32_t First{};

    uint32_t Second{};

    float RestLength{};

    // How soft it is, the inverse of the stiffness, in meters per newton: 0 is a rigid rod, 0.01 a spring stretched by 1 cm by a force of
    // 1 N. It does not depend on the step nor on the substeps.
    float Compliance{0.f};
};

// How the particles of an object collide: each is a sphere, that does not go into the others nor through the planes.
struct ParticleCollision {
    // In meters. 0: the particles do not collide.
    float Radius{0.f};

    // Whether the particles of the object collide with each other, e.g. a block of marbles. The ones of a rope do not: its segments are
    // shorter than it is thick.
    bool WithEachOther{false};
};

// Moves particles linked by constraints, with XPBD (extended position based dynamics) in small steps. A step is divided into
// substeps, and in each of them:
// 1. the particles move freely, with their velocity and the gravity;
// 2. every constraint moves its particles once, as much as it needs to be satisfied, weighed by their masses and its compliance; then
//    every contact, the same way: two particles that overlap are pushed apart, a particle under a plane is pushed back above it;
// 3. the velocities become what the particles really did: the free motion, plus what the constraints added to it;
// 4. the contacts of the substep set the velocities along their normals: as fast as the restitution says, and no faster. Otherwise two
//    particles pushed out of each other would fly apart at (overlap / substep), many meters per second for a few centimeters.
// Step 3 is usually written (now - before) / substep. Here it is the velocity plus the corrections / substep, which is the same but
// precise: subtracting two nearly equal positions, and dividing by a substep of a thousandth of a second, would make the rounding of the
// positions a thousand times larger (measured: the momentum drifted by 0.1% in 3 seconds).
//
// It knows nothing about the scene: the particles are not entities, but rows of flat arrays, one for each property, addressed by their
// index. The loops then read contiguous memory, the arrays can go to the GPU as they are, and the objects of the scene that are made
// of particles keep the ranges of theirs. The ranges of the removed objects are given to the next ones: the others never move.
//
// The contacts are found once for each step, not for each substep: the pairs of particles that may touch during the step, given how fast
// they go, from a SpatialHash. In the substeps only those pairs are checked, and pushed apart if they overlap.
//
// The positions are floats, relative to the origin of the solver: keep the particles within a few hundred meters of it. Far from it, a
// slow particle moves less than the smallest step of a float in a substep, and stops (see ParticleSolverTests).
class ParticleSolver {
public:
    explicit ParticleSolver(ParticleSolverSettings settings = {});

    // Adds contiguous particles: an object. inverseMasses: 1 / mass in kilograms, or 0 for a fixed particle, which does not move unless it is
    // moved with SetPosition() or MoveFixedParticle().
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    // The particles become fixed and still, and their place is given to the next ones. Remove their constraints first.
    void RemoveParticles(ParticleRange particles);

    // The particles must exist.
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    void RemoveDistanceConstraints(ConstraintRange constraints);

    // A single particle. mass: in kilograms, more than 0. radius: of its sphere, 0 if it does not collide. Returns its index.
    [[nodiscard]] uint32_t AddParticle(glm::vec3 position, float mass, float radius = 0.f);

    // A particle that does not move, as if its mass was infinite: e.g. the point a rope hangs from.
    [[nodiscard]] uint32_t AddFixedParticle(glm::vec3 position, float radius = 0.f);

    // The planes that the colliding particles stay above, on the side their normals point to: dot(Normal, position) + Distance >= radius.
    void SetPlanes(std::span<const Plane> planes);

    // A single constraint. Returns its index.
    uint32_t AddDistanceConstraint(DistanceConstraint constraint);

    // Keeps two particles at the distance they are now.
    uint32_t AddDistanceConstraint(uint32_t first, uint32_t second, float compliance = 0.f);

    // Advances the simulation by deltaSeconds, e.g. a fixed step of FrameTime.
    void Step(float deltaSeconds);

    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    // Moves a fixed particle to position during the next step, a part in each substep: what it holds is pulled as by a real motion, at its
    // velocity. E.g. the point a rope hangs from, when the object it hangs from moves.
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    // Puts a particle at position at once: a teleport. What a fixed particle moved this way holds is jerked there in the first substep, and
    // stopped: it gets none of the motion.
    void SetPosition(uint32_t particle, glm::vec3 position);

    // Moves all the particles by offset, e.g. when the origin of the solver changes.
    void Translate(glm::vec3 offset);

    [[nodiscard]] float GetDistance(uint32_t first, uint32_t second) const;

    // Also of the free places, which hold still, fixed particles.
    [[nodiscard]] std::span<const glm::vec3> GetPositions() const { return _positions; }

    [[nodiscard]] std::span<const glm::vec3> GetVelocities() const { return _velocities; }

    // 0 for the particles that do not collide, and for the free places.
    [[nodiscard]] std::span<const float> GetRadii() const { return _radii; }

    // The pairs of particles that the last step checked for contacts.
    [[nodiscard]] std::size_t GetContactPairCount() const { return _contactPairs.size(); }

    // Also the free places, which hold constraints of a particle with itself, that do nothing.
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const { return _distanceConstraints; }

    // Places for particles, used and free.
    [[nodiscard]] std::size_t GetParticleCount() const { return _positions.size(); }

    [[nodiscard]] const ParticleSolverSettings& GetSettings() const { return _settings; }

    void SetSettings(const ParticleSolverSettings settings) { _settings = settings; }

private:
    // The arrays grow when there is no place left.
    [[nodiscard]] uint32_t _allocateParticles(uint32_t count);

    [[nodiscard]] uint32_t _allocateConstraints(uint32_t count);

    void _integrate(float substepSeconds);

    void _solveDistanceConstraints(float substepSeconds);

    // The pairs of colliding particles that may touch during a step of deltaSeconds.
    void _findContactPairs(float deltaSeconds);

    // Also remembers the contacts that touched, for _solveContactVelocities().
    void _solveContacts();

    void _solveContactVelocities(float substepSeconds);

    // Moves two particles along direction (from the second to the first), as much as deltaLambda says, weighed by their inverse masses.
    void _push(uint32_t first, uint32_t second, glm::vec3 direction, float deltaLambda);

    void _updateVelocities(float substepSeconds);

    // A fixed particle on its way during the current step (see MoveFixedParticle).
    struct FixedParticleMove {
        uint32_t Particle{};
        glm::vec3 Start{};
        glm::vec3 Target{};
    };

    ParticleSolverSettings _settings{};

    std::vector<FixedParticleMove> _fixedParticleMoves{};

    // The particles: an element of each array for each of them. Separate arrays, because the steps of a substep read different ones.
    std::vector<glm::vec3> _positions{};

    std::vector<glm::vec3> _velocities{};

    // How much the constraints moved the particles in the current substep.
    std::vector<glm::vec3> _corrections{};

    // 1 / mass: how much a particle moves when pushed. 0: it does not move. What the solver uses: never divided by.
    std::vector<float> _inverseMasses{};

    // Of the sphere of each particle: 0 if it does not collide.
    std::vector<float> _radii{};

    // The particles of the same group do not collide with each other (the ones of a rope); 0 is no group: they collide with everything.
    std::vector<uint32_t> _groups{};

    uint32_t _nextGroup{1};

    std::vector<Plane> _planes{};

    // Two particles that may touch during the current step.
    struct ContactPair {
        uint32_t First{};
        uint32_t Second{};
    };

    std::vector<ContactPair> _contactPairs{};

    // A contact that pushed in the current substep.
    struct TouchingContact {
        uint32_t First{};
        // StaticSide for a plane.
        uint32_t Second{};
        // From the second to the first.
        glm::vec3 Normal{};
        // How fast they were going apart (negative: getting closer) before the contact pushed them.
        float NormalSpeedBefore{};
    };

    static constexpr uint32_t StaticSide{0xFFFFFFFF};

    std::vector<TouchingContact> _touchingContacts{};

    // Scratch memory of _findContactPairs(), kept from step to step.
    std::vector<uint32_t> _collidingParticles{};

    SpatialHash _spatialHash{};

    // A single array: all the fields of a constraint are always used together.
    std::vector<DistanceConstraint> _distanceConstraints{};

    // Which places are used, in the arrays above.
    RangeAllocator _particleRanges{};

    RangeAllocator _constraintRanges{};
};
