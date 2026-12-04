#pragma once

#include "DataStructures/Box.h"
#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/ColoredConstraints.h"
#include "Physics/MovingPlanes.h"
#include "Physics/MovingSolids.h"
#include "Physics/ParticleRange.h"
#include "Physics/SpatialHash.h"

#include <glm/gtc/quaternion.hpp>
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

    // How hard a contact holds what slides along it, of how hard it pushes: 0 is ice, 0.5 wood on wood, 1 rubber. What stays on a
    // slope stays on the ones whose tangent is less than this.
    float Friction{0.f};
};

// How the particles of an object collide: each is a sphere, that does not go into the others nor through the planes.
struct ParticleCollision {
    // In meters. 0: the particles do not collide.
    float Radius{0.f};

    // Whether the particles of the object collide with each other, e.g. a block of marbles. The ones of a rope do not: its segments are
    // shorter than it is thick.
    bool WithEachOther{false};

    // In meters, for an object whose particles do not collide with each other: the ones that are further than this when the object
    // is at rest (where they are when they are added) are kept this far from each other all the same. The others, which are next
    // to each other in it, are left to what links them. A cloth that does not go through itself: its threads are not there, only
    // its particles, so this is as long as a thread, or a particle goes through the square that four others make.
    // These particles go no faster than ParticleSolver::SelfTravelShare of this in a substep: 12 m/s for 10 cm and 10 substeps
    // in a step of 1/60 s, and the more the substeps the faster.
    // 0: they all go through each other.
    float SelfDistance{0.f};
};

// Moves particles linked by constraints, with XPBD (extended position based dynamics) in small steps. A step is divided into
// substeps, and in each of them:
// 1. the particles move freely, with their velocity and the gravity;
// 2. every constraint moves its particles once, as much as it needs to be satisfied, weighed by their masses and its compliance; then
//    every contact, the same way: two particles that overlap are pushed apart, a particle under a plane is pushed back above it, one
//    in a solid is pushed out of it;
// 3. the velocities become what the particles really did: the free motion, plus what the constraints added to it. Of the push of a
//    contact, only the part that stops what the two were coming closer by in this substep, and a little more: the rest takes them out
//    of an overlap that was already there (left by a hard impact, by a plane put on them), which moves them but is not a motion.
//    Counted as one, a few centimeters of overlap are many meters per second (overlap / substep): measured, the spheres of a pile
//    hit at 36 m/s were thrown back up at 30 m/s, again and again;
// 4. the contacts of the substep set the velocities along their normals: as fast as the restitution says, and no faster.
// Friction is part of step 2: a contact that pushes also takes back what its two sides slid along each other in the substep, all of
// it or as much as the friction times its push (Coulomb). In the positions, as the push: what is at rest on a slope stays where it is,
// while taking the speed away afterwards would let it go down by what the gravity moves it in a substep, every substep (1.6 cm/s).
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
// only where another object is, and never among themselves. The ones of an object that is kept out of itself (SelfDistance) are
// looked for on their own, among the ones of that object: the pairs that are near when the step begins, within what a particle
// may travel in it. They may travel little: nothing looks for what a particle of such an object meets on its way in a substep,
// and two that are across each other stay so, so they are kept from going far enough to get there. In three ways, as M. Mueller
// does in Ten Minute Physics 15 for the first, and as "Small Steps in Physics Simulation" (Macklin et al., 2019, eq. 10) for the
// third: their velocity is cut when a substep begins (SelfTravelShare); what holds the object carries it as a whole when it goes
// faster than they can follow (CarryParticles(), which PhysicsSystem calls); and out of a collider they are in they come at that
// speed, not at once. What the constraints and the other particles move them by in a substep is not limited.
// Measured on a cloth of 121 particles that hangs by two corners and folds onto the floor: two of them get within 0.89 of the
// distance they are kept at, for a moment, while it falls (0.65 on the GPU, which is softer: see GpuParticleSolver), and are at
// it when the cloth lies, on both. Before the velocities were cut, with the pairs looked for where each particle was going:
// 0.16, what holds the particles of an object together turning them during the step.
// The particles next to each other in the object are not kept apart this way, but left to what links them: kept apart too, at the
// distance they are at rest, the folds of that cloth never came to rest (between 0.6 and 0.96 of the distance), the contacts
// undoing what the constraints did, and a step cost twice as much.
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
    [[nodiscard]] std::span<const Plane> GetPlanes() const { return _planes.Get(); }

    // The solids that the colliding particles stay out of: spheres and boxes, which nothing moves but MoveSolid(). As the planes:
    // put there at once, the particles that are then inside one are taken out of it, not thrown. A particle that goes further than
    // a solid is thick in a substep goes through it: they are looked for where the particles are, not along their way.
    void SetSolids(std::span<const Solid> solids);

    // Moves a solid (its index in the ones set) to where target is during the next step, a part in each substep: the particles
    // it meets get its motion, and the ones that lie on it are carried by it, as much as the friction holds them.
    void MoveSolid(uint32_t solid, const Solid& target);

    // Where the solids are now.
    [[nodiscard]] std::span<const Solid> GetSolids() const { return _solids.Get(); }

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

    // Moves the particles as a whole: turned by rotation around pivot, then moved by translation, and their velocities turned
    // with them. Not a motion: nothing is pushed, pulled or met on the way, and the particles keep the shape and the velocities
    // they had, seen by who is carried with them. For an object whose entity jumps, or goes faster than the object can follow: as
    // the teleport of the cloths of NvCloth and of Unreal ("transform positions and velocities and thus keep the simulation
    // state, just translate it to a new pose").
    void CarryParticles(ParticleRange particles, glm::vec3 pivot, glm::quat rotation, glm::vec3 translation);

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
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const { return _constraints.Get(); }

    // The color of each distance constraint: no two constraints of a color move the same particle, except the ones of SerialColor.
    // NoColor for the ones that move nothing (between two fixed particles), and for the free places.
    [[nodiscard]] std::span<const uint8_t> GetConstraintColors() const { return _constraints.GetColors(); }

    // How many colors there are, up to the last one that a constraint has.
    [[nodiscard]] uint32_t GetConstraintColorCount() const { return _constraints.GetColorCount(); }

    // The color of the constraints that found all the others taken at one of their particles, which more than 63 constraints move:
    // they are solved one after the other.
    static constexpr uint8_t SerialColor{ColoredConstraints::SerialColor};

    static constexpr uint8_t NoColor{ColoredConstraints::NoColor};

    // Two particles closer than this are in the same place: there is no direction to push them apart along. Far below any rest length,
    // above the lengths whose direction is only rounding.
    static constexpr float SamePlaceDistance{1e-9f};

    // Leaving an overlap that was already there may add as much speed as the gravity gives in these many substeps: 0.26 m/s with 10
    // substeps. Some of it is needed: the spheres of a pile at rest overlap a little, the more the taller the pile, because each contact
    // is solved once in a substep, and what holds them up is the push out of that overlap. Measured on a column of 20 spheres: with none
    // it sinks into itself by 43 cm, with 16 by 7 mm. More is not: with 60 the spheres of that column, hit at 35 m/s, come back up
    // at 1.8 m/s, with 250 at 14 m/s, and with no limit they never stop.
    static constexpr float LeavingSubsteps{16.f};

    // Impacts slower than what the gravity adds in these many substeps do not bounce. Otherwise a particle at rest on the floor, which
    // the gravity pushes into it at every substep, would bounce up by a little every time.
    static constexpr float RestingSubsteps{2.f};

    // Two particles of an object that is kept out of itself go through each other when they are no further than this at rest, in
    // the distance they are kept at: the ones at that distance and the ones a rounding beyond it, as the particles of a cloth along
    // its threads.
    static constexpr float NextToEachOther{1.001f};

    // How far a particle of an object that is kept out of itself goes in a substep at the most, of the distance it is kept at:
    // its velocity is cut to that, when the substep begins. Nothing looks for what a particle meets on its way in a substep: one
    // that went further than the object is thick would be on the other side of it before anything pushed it back, and what is
    // across stays across. From M. Mueller, Ten Minute Physics 15, "Self-collisions"
    // (matthias-research.github.io/pages/tenMinutePhysics/15-selfCollision.html): maxVelocity = 0.2 * thickness / dt.
    // What the constraints and the contacts move a particle by in a substep is not limited, only what it does with it afterwards.
    static constexpr float SelfTravelShare{0.2f};

    // 0 for the fixed particles, and for the free places.
    [[nodiscard]] std::span<const float> GetInverseMasses() const { return _inverseMasses; }

    // Places for particles, used and free.
    [[nodiscard]] std::size_t GetParticleCount() const { return _positions.size(); }

    [[nodiscard]] const ParticleSolverSettings& GetSettings() const { return _settings; }

    void SetSettings(const ParticleSolverSettings settings) { _settings = settings; }

private:
    // The arrays grow when there is no place left.
    [[nodiscard]] uint32_t _allocateParticles(uint32_t count);

    void _integrate(float substepSeconds);

    void _solveDistanceConstraints(float substepSeconds);

    // The pairs of colliding particles that may touch during a step of deltaSeconds.
    void _findContactPairs(float deltaSeconds);

    // Which of the colliding particles may touch another one in the step: from _collidingParticles and their motions in _stepMotions,
    // to _searchedParticles and theirs. slack: how much further than its motion says a particle may go.
    void _chooseSearchedParticles(float slack);

    // Adds the pairs of particles of the same object that may get closer than its SelfDistance during a step.
    void _findSelfPairs();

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

    // Where each particle was when it was added: how far two of an object are when it is at rest. And how far from the others of
    // its object it is kept: 0 for the ones that are not.
    std::vector<glm::vec3> _restPositions{};

    std::vector<float> _selfDistances{};

    // The objects that are kept out of themselves.
    std::vector<ParticleRange> _selfObjects{};

    // The ones the colliding particles stay above.
    MovingPlanes _planes{};

    // The ones they stay out of.
    MovingSolids _solids{};

    // Two particles that may touch during the current step.
    struct ContactPair {
        uint32_t First{};
        uint32_t Second{};
        // How far from each other they are kept. 0: as far as their radii say.
        float Distance{0.f};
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

    // Of the particles of an object that is kept out of itself, with them.
    SpatialHash _selfHash{};

    std::vector<uint32_t> _selfParticles{};

    // The distance constraints, and the color of each.
    ColoredConstraints _constraints{};

    // Which places are used, in the arrays of the particles.
    RangeAllocator _particleRanges{};
};
