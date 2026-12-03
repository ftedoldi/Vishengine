#pragma once

#include "DataStructures/Box.h"
#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/ParticleRange.h"
#include "Physics/SpatialHash.h"

#include <glm/vec3.hpp>

#include <array>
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
// 3. the velocities become what the particles really did: the free motion, plus what the constraints added to it. Of the push of a
//    contact, only the part that stops what the two were coming closer by in this substep, and a little more: the rest takes them out
//    of an overlap that was already there (left by a hard impact, by a plane put on them), which moves them but is not a motion.
//    Counted as one, a few centimeters of overlap are many meters per second (overlap / substep): measured, the spheres of a pile
//    hit at 36 m/s were thrown back up at 30 m/s, again and again;
// 4. the contacts of the substep set the velocities along their normals: as fast as the restitution says, and no faster.
// Step 3 is usually written (now - before) / substep. Here it is the velocity plus the corrections / substep, which is the same but
// precise: subtracting two nearly equal positions, and dividing by a substep of a thousandth of a second, would make the rounding of the
// positions a thousand times larger (measured: the momentum drifted by 0.1% in 3 seconds).
//
// The distance constraints are solved by color: each has one, and no two of a color move the same particle (graph coloring), so that
// none of a color sees the corrections of another of that color. They can then be solved in any order, or all at once, by several
// threads or on the GPU, with the same result. Color after color is still one after the other, as XPBD wants.
//
// It knows nothing about the scene: the particles are not entities, but rows of flat arrays, one for each property, addressed by their
// index. The loops then read contiguous memory, the arrays can go to the GPU as they are, and the objects of the scene that are made
// of particles keep the ranges of theirs. The ranges of the removed objects are given to the next ones: the others never move.
//
// The contacts are found once for each step, not for each substep: the pairs of particles that may touch during the step, given where
// each is going, from a SpatialHash. In the substeps only those pairs are checked, and pushed apart if they overlap.
// Only the particles that have something to touch are searched: the ones of an object that does not collide with itself, as a cloth,
// only where another object is, and never among themselves.
// Where it is going: straight, at the velocity it has when the step begins, or less far if a plane or a particle on its way stops it.
// A particle that an impact throws elsewhere during the step may miss, for the rest of that step, the ones it was not going to meet:
// it is then taken out of them, slowly.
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
    // Put there at once: the particles that are then under a plane are taken out of it, not thrown.
    void SetPlanes(std::span<const Plane> planes);

    // Moves a plane (its index in the ones set) to target during the next step, a part in each substep: the particles it meets get its
    // motion, as from a floor that rises under them. Turned by more than a right angle, it is put there at once.
    void MovePlane(uint32_t plane, const Plane& target);

    // Where the planes are now.
    [[nodiscard]] std::span<const Plane> GetPlanes() const { return _planes; }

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

    // Moves all the particles and the planes by offset, e.g. when the origin of the solver changes: nothing moves for them.
    void Translate(glm::vec3 offset);

    [[nodiscard]] float GetDistance(uint32_t first, uint32_t second) const;

    // Also of the free places, which hold still, fixed particles.
    [[nodiscard]] std::span<const glm::vec3> GetPositions() const { return _positions; }

    [[nodiscard]] std::span<const glm::vec3> GetVelocities() const { return _velocities; }

    // 0 for the particles that do not collide, and for the free places.
    [[nodiscard]] std::span<const float> GetRadii() const { return _radii; }

    // The pairs of particles that the last step checked for contacts.
    [[nodiscard]] std::size_t GetContactPairCount() const { return _contactPairs.size(); }

    // The particles that the last step looked for pairs among: the ones that had something to touch.
    [[nodiscard]] std::size_t GetSearchedParticleCount() const { return _searchedParticles.size(); }

    // Also the free places, which hold constraints of a particle with itself, that do nothing.
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const { return _distanceConstraints; }

    // The color of each distance constraint: no two constraints of a color move the same particle, except the ones of SerialColor.
    // NoColor for the ones that move nothing (between two fixed particles), and for the free places.
    [[nodiscard]] std::span<const uint8_t> GetConstraintColors() const { return _constraintColors; }

    // How many colors there are, up to the last one that a constraint has.
    [[nodiscard]] uint32_t GetConstraintColorCount() const;

    // The color of the constraints that found all the others taken at one of their particles, which more than 63 constraints move:
    // they are solved one after the other.
    static constexpr uint8_t SerialColor{63};

    static constexpr uint8_t NoColor{255};

    // 0 for the fixed particles, and for the free places.
    [[nodiscard]] std::span<const float> GetInverseMasses() const { return _inverseMasses; }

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

    // Gives a constraint the first color that no other constraint has at the particles it moves, and takes it there.
    [[nodiscard]] uint8_t _takeColor(const DistanceConstraint& constraint);

    // Makes _coloredConstraints from the constraints and their colors.
    void _sortConstraintsByColor();

    // The pairs of colliding particles that may touch during a step of deltaSeconds.
    void _findContactPairs(float deltaSeconds);

    // Which of the colliding particles may touch another one in the step: from _collidingParticles and their motions in _stepMotions,
    // to _searchedParticles and theirs. slack: how much further than its motion says a particle may go.
    void _chooseSearchedParticles(float slack);

    // Also remembers the contacts that touched, for _solveContactVelocities().
    void _solveContacts(float substepSeconds);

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

    // Where the planes are now: during a step, in its current substep.
    std::vector<Plane> _planes{};

    // Where each plane was when the current step began, and where it is at its end: the same place, for the ones that are still.
    std::vector<Plane> _planeStarts{};

    std::vector<Plane> _planeTargets{};

    // How fast the surface of a plane goes along its normal during the current step, where a position is:
    // dot(Gradient, position) + Offset. It depends on the position when the plane turns.
    struct PlaneSpeed {
        glm::vec3 Gradient{};
        float Offset{};
    };

    std::vector<PlaneSpeed> _planeSpeeds{};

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
        // How fast the static side goes along the normal: a plane that moves.
        float StaticSpeed{};
    };

    static constexpr uint32_t StaticSide{0xFFFFFFFF};

    std::vector<TouchingContact> _touchingContacts{};

    // The particles with a radius, found by _findContactPairs() for the step: the ones that the planes stop.
    std::vector<uint32_t> _collidingParticles{};

    // The rest is scratch memory of _findContactPairs(), kept from step to step.

    // The ones of _collidingParticles that may touch another particle in the step: the ones that collide with everything, and the
    // ones of an object where another object is.
    std::vector<uint32_t> _searchedParticles{};

    // For each of _searchedParticles, whether it looks among the particles of the objects: 1 for the ones of an object that is near
    // another object.
    std::vector<uint8_t> _searchesGrouped{};

    // The particles that were added together and do not collide with each other, or some next to each other that collide with
    // everything: where they may be during the step, and where the objects near them may.
    struct SweptObject {
        Box Bounds{};

        // Of the other objects whose bounds meet the ones of this. Only for an object that does not collide with itself.
        Box Partners{};

        // In _collidingParticles.
        uint32_t First{};

        uint32_t Count{};

        // Its particles do not collide with each other.
        bool IsGrouped{};

        // One of those objects is grouped too.
        bool MeetsGrouped{};
    };

    std::vector<SweptObject> _sweptObjects{};

    // The objects, sorted by where their bounds begin along X.
    std::vector<uint32_t> _objectOrder{};

    // How far each particle goes in the step: an element for each of _collidingParticles at first, then for each of
    // _searchedParticles.
    std::vector<glm::vec3> _stepMotions{};

    // To find what most of them do.
    std::vector<glm::vec3> _sortedMotions{};

    // The points of the path of each searched particle that are put in a SpatialHash, one after the other: one for a slow particle,
    // more for a fast one. For each point, which of _searchedParticles it is of.
    std::vector<glm::vec3> _samplePositions{};

    std::vector<uint32_t> _sampleOwners{};

    // Which samples are of particles that collide with everything, and which of particles of the objects.
    std::vector<uint32_t> _looseSamples{};

    std::vector<uint32_t> _groupedSamples{};

    // Where the samples of each of _searchedParticles begin, and where the ones of the next begin: one more element than them.
    std::vector<uint32_t> _firstSamples{};

    // For each of _searchedParticles, the last pass of the search that found it: a particle with several samples is found several times.
    std::vector<uint32_t> _lastFinders{};

    // What each of _searchedParticles does in the step. Still: it nearly stays where it is. Fast: it goes straight. Stoppable: fast,
    // but a plane or a particle on its way may stop it, anywhere along its path.
    enum class MotionKind : uint8_t { Still, Fast, Stoppable };

    std::vector<MotionKind> _motionKinds{};

    // The ones of _searchedParticles that are stoppable, in the order they are found to be.
    std::vector<uint32_t> _stoppables{};

    // The pairs that touch only if a stoppable particle is stopped.
    std::vector<ContactPair> _stoppedPairs{};

    // Of the samples of the particles that collide with everything, and of the ones of the objects.
    SpatialHash _spatialHash{};

    SpatialHash _groupedHash{};

    // A single array: all the fields of a constraint are always used together.
    std::vector<DistanceConstraint> _distanceConstraints{};

    // For each of them: see GetConstraintColors().
    std::vector<uint8_t> _constraintColors{};

    // For each particle, the colors of the constraints that move it: a bit for each color. Always 0 for a fixed particle, which no
    // constraint moves: any number of constraints of a color can hold onto it.
    std::vector<uint64_t> _particleColors{};

    // The constraints that move something, sorted by color: what a substep solves. Made again, before the next step, when a constraint
    // is added or removed.
    std::vector<DistanceConstraint> _coloredConstraints{};

    // Where the constraints of each color begin in _coloredConstraints, and where the ones of the next begin.
    std::array<uint32_t, SerialColor + 2> _colorStarts{};

    bool _areColoredConstraintsStale{false};

    // Which places are used, in the arrays above.
    RangeAllocator _particleRanges{};

    RangeAllocator _constraintRanges{};
};
