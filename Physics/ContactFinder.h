#pragma once

#include "DataStructures/Box.h"
#include "Physics/ContactPair.h"
#include "Physics/MovingPlanes.h"
#include "Physics/MovingSolids.h"
#include "Physics/ParticleArrays.h"
#include "Physics/ParticleRange.h"
#include "Physics/ParticleSolverSettings.h"
#include "Physics/SpatialHash.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// The contacts of a ParticleSolver are found once for each step, not for each substep: the pairs of particles that may touch during
// the step, given where each is going (see ParticleSolver for how). The ContactSolver checks only those pairs in the substeps.
// It finds them in stages, one after the other, each a private function that leaves what the next one reads in the scratch memory
// below, which is kept from step to step:
// 1. the particles with a radius, and how far each goes in the step;
// 2. of those, the ones that have something to touch: all the ones that collide with everything, and the ones of an object only where
//    another object is (sort and sweep of the boxes the objects sweep);
// 3. what each of them does: it stays nearly still, goes straight, or may be stopped on its way by a plane, a solid or a particle;
// 4. what most of them do: their paths are seen by who goes that way;
// 5. the points of their paths, in two SpatialHash: of the ones that collide with everything, and of the ones of the objects;
// 6. the pairs that touch going straight, then the ones that touch only if one of the two is stopped;
// 7. the pairs of the particles of an object that is kept out of itself, among themselves.
// Only on the CPU: the GpuParticleSolver has its own search.
class ContactFinder {
public:
    // The pairs that may touch during a step of deltaSeconds that begins now. fixedParticleMoves: where the fixed particles that are
    // moved go during it. selfObjects: the objects that are kept out of themselves.
    void Find(const ParticleArrays& particles, std::span<const FixedParticleMove> fixedParticleMoves, std::span<const ParticleRange> selfObjects,
              const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, float deltaSeconds);

#pragma region Getters

    // Of the last step.
    [[nodiscard]] std::span<const ContactPair> GetPairs() const;

    // The particles with a radius, in the order of their indices: the ones that the planes and the solids stop.
    [[nodiscard]] std::span<const uint32_t> GetCollidingParticles() const;

    // The particles that the last step looked for pairs among: the ones that had something to touch.
    [[nodiscard]] std::size_t GetSearchedParticleCount() const;

#pragma endregion

private:
    // What each of _searchedParticles does in the step. Still: it nearly stays where it is. Fast: it goes straight. Stoppable: fast,
    // but a plane or a particle on its way may stop it, anywhere along its path.
    enum class MotionKind : uint8_t { Still, Fast, Stoppable };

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

    // What the stages know about the current step, from one to the next.
    struct StepValues {
        // What the velocity of a particle does not say about how far it goes: what the gravity adds during the step.
        float Slack{};

        float MaxRadius{};

        // Less far than this in the step: still.
        float StillTravel{};

        // How many of _searchedParticles are not still, among the ones that collide with everything and among the ones of the objects.
        uint32_t MovingLooseCount{};

        uint32_t MovingGroupedCount{};

        // What most of them do in the step.
        glm::vec3 CommonMotion{};

        // How many points, at most, along what most do, for where a particle that is stopped goes back to.
        uint32_t CommonSampleCount{};

        // How far from each point of its path a particle looks for the points of the others: going straight, and also if it may be
        // stopped.
        float StraightReach{};

        float Reach{};

        // Some particle has more than one point.
        bool HasPaths{};

        // The current pass of the search: see _lastFinders.
        uint32_t Pass{};
    };

    // The pairs of particles of different objects, or that collide with everything: stages 1 to 6.
    void _findParticlePairs(const ParticleArrays& particles, std::span<const FixedParticleMove> fixedParticleMoves, const MovingPlanes& planes,
                            const MovingSolids& solids, const ParticleSolverSettings& settings, float deltaSeconds);

    // _collidingParticles, and their motions in _stepMotions.
    void _collectMotions(const ParticleArrays& particles, std::span<const FixedParticleMove> fixedParticleMoves, float deltaSeconds);

    // Which of the colliding particles may touch another one in the step: from _collidingParticles and their motions in _stepMotions,
    // to _searchedParticles and theirs.
    void _chooseSearchedParticles(const ParticleArrays& particles);

    void _classifyMotions(const ParticleArrays& particles, const MovingPlanes& planes, const MovingSolids& solids);

    void _findCommonMotion(const ParticleArrays& particles);

    // The points of the paths, and the two SpatialHash of them.
    void _samplePaths(const ParticleArrays& particles);

    void _findStraightPairs(const ParticleArrays& particles);

    void _findStoppedPairs(const ParticleArrays& particles);

    // Adds the pairs of particles of the same object that may get closer than its SelfDistance during a step.
    void _findSelfPairs(const ParticleArrays& particles, std::span<const ParticleRange> selfObjects, uint32_t substeps);

    // Of one of _searchedParticles, by its index there.
    [[nodiscard]] glm::vec3 _positionOf(const ParticleArrays& particles, uint32_t index) const;

    [[nodiscard]] bool _isGrouped(const ParticleArrays& particles, uint32_t index) const;

    // Not two particles of the same group, nor two that do not move.
    [[nodiscard]] bool _canCollide(const ParticleArrays& particles, uint32_t firstIndex, uint32_t secondIndex) const;

    [[nodiscard]] float _touchingDistance(const ParticleArrays& particles, uint32_t firstIndex, uint32_t secondIndex) const;

    // Do the two touch during the step, each going straight?
    [[nodiscard]] bool _touchGoingStraight(const ParticleArrays& particles, uint32_t firstIndex, uint32_t secondIndex) const;

    // A fast particle that something may stop on its way: it is looked for along all of it.
    void _makeStoppable(const ParticleArrays& particles, uint32_t index);

    std::vector<ContactPair> _pairs{};

    std::vector<uint32_t> _collidingParticles{};

    // The rest is scratch memory of the stages.

    StepValues _step{};

    // The ones of _collidingParticles that may touch another particle in the step: the ones that collide with everything, and the
    // ones of an object where another object is.
    std::vector<uint32_t> _searchedParticles{};

    // For each of _searchedParticles, whether it looks among the particles of the objects: 1 for the ones of an object that is near
    // another object.
    std::vector<uint8_t> _searchesGrouped{};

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
};
