#pragma once

#include "DataStructures/Box.h"
#include "DataStructures/SpatialHash.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolverSettings.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Finds on the CPU the pairs of particles that may touch during a step, once for all its substeps. See
 *  Docs/Physics.md.
 */
class ContactFinder {
public:
    /**
     * \brief Finds the pairs of particles that may touch during a step, before it begins. What was found for the step
     *  before is lost.
     * \param particles The particles, where they are when the step begins.
     * \param usedEnd One past the last place that holds a particle: the places from there on are free.
     * \param fixedParticleMoves The fixed particles that go somewhere during the step.
     * \param selfObjects The objects whose particles have a ParticleCollision::SelfDistance.
     * \param planes The planes, which know where they are and where they go.
     * \param solids The solids, which know where they are and where they go.
     * \param settings How the particles are simulated.
     * \param deltaSeconds The time that passes in the step, in seconds.
     */
    void Find(const ParticleArrays& particles, std::size_t usedEnd, std::span<const FixedParticleMove> fixedParticleMoves,
              std::span<const ParticleRange> selfObjects, const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, float deltaSeconds);

#pragma region Getters

    /**
     * \brief Gives what was found for the last step.
     * \return The contacts to look at in each substep. Valid until the next ones are found.
     */
    [[nodiscard]] FoundContacts GetFound() const;

    /**
     * \brief Tells how many particles looked for others to touch in the last step.
     * \return The number of the particles. The ones that only had their own object to touch are not counted.
     */
    [[nodiscard]] std::size_t GetSearchedParticleCount() const;

#pragma endregion

private:
    // Stoppable: fast, but something on its way may stop it.
    enum class MotionKind : uint8_t { Still, Fast, Stoppable };

    // An object, or consecutive particles without a group: where they may be during the step.
    struct SweptObject {
        Box Bounds{};

        // Of the other objects it meets. Only for a grouped object.
        Box Partners{};

        // In _collidingParticles.
        uint32_t First{};

        uint32_t Count{};

        // Its particles do not collide with each other.
        bool IsGrouped{};

        // One of those objects is grouped too.
        bool MeetsGrouped{};
    };

    // Passed from stage to stage.
    struct StepValues {
        // What the gravity adds in the step.
        float Slack{};

        float MaxRadius{};

        // Less far than this in the step: still.
        float StillTravel{};

        // Of _searchedParticles, the ones that are not still: without a group, and of the objects.
        uint32_t MovingLooseCount{};

        uint32_t MovingGroupedCount{};

        // What most of them do in the step.
        glm::vec3 CommonMotion{};

        uint32_t CommonSampleCount{};

        // How far a point looks for the others: going straight, and if it may be stopped.
        float StraightReach{};

        float Reach{};

        // Some particle has more than one point.
        bool HasPaths{};

        // See _lastFinders.
        uint32_t Pass{};
    };

    // Stages 1 to 6.
    void _findParticlePairs(const ParticleArrays& particles, std::size_t usedEnd, std::span<const FixedParticleMove> fixedParticleMoves,
                            const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, float deltaSeconds);

    void _collectMotions(const ParticleArrays& particles, std::size_t usedEnd, std::span<const FixedParticleMove> fixedParticleMoves, float deltaSeconds);

    void _chooseSearchedParticles(const ParticleArrays& particles);

    void _classifyMotions(const ParticleArrays& particles, const MovingPlanes& planes, const MovingSolids& solids);

    void _findCommonMotion(const ParticleArrays& particles);

    void _samplePaths(const ParticleArrays& particles);

    void _findStraightPairs(const ParticleArrays& particles);

    void _findStoppedPairs(const ParticleArrays& particles);

    void _findSelfPairs(const ParticleArrays& particles, std::span<const ParticleRange> selfObjects, uint32_t substeps);

    // By its index in _searchedParticles.
    [[nodiscard]] glm::vec3 _positionOf(const ParticleArrays& particles, uint32_t index) const;

    [[nodiscard]] bool _isGrouped(const ParticleArrays& particles, uint32_t index) const;

    // Not two particles of the same group, nor two that do not move.
    [[nodiscard]] bool _canCollide(const ParticleArrays& particles, uint32_t firstIndex, uint32_t secondIndex) const;

    [[nodiscard]] float _touchingDistance(const ParticleArrays& particles, uint32_t firstIndex, uint32_t secondIndex) const;

    [[nodiscard]] bool _touchGoingStraight(const ParticleArrays& particles, uint32_t firstIndex, uint32_t secondIndex) const;

    void _makeStoppable(const ParticleArrays& particles, uint32_t index);

    std::vector<ContactPair> _pairs{};

    std::vector<uint32_t> _collidingParticles{};

    // The rest is scratch memory of the stages.

    StepValues _step{};

    // The ones of _collidingParticles that may touch something in the step.
    std::vector<uint32_t> _searchedParticles{};

    // 1 for a particle of an object near another object.
    std::vector<uint8_t> _searchesGrouped{};

    std::vector<SweptObject> _sweptObjects{};

    // Sorted by where they begin along X.
    std::vector<uint32_t> _objectOrder{};

    // Of _collidingParticles, then of _searchedParticles.
    std::vector<glm::vec3> _stepMotions{};

    std::vector<glm::vec3> _sortedMotions{};

    // The points of the paths, and which of _searchedParticles each is of.
    std::vector<glm::vec3> _samplePositions{};

    std::vector<uint32_t> _sampleOwners{};

    std::vector<uint32_t> _looseSamples{};

    std::vector<uint32_t> _groupedSamples{};

    // One more element than _searchedParticles.
    std::vector<uint32_t> _firstSamples{};

    // The last pass that found each: a particle with several points is found several times.
    std::vector<uint32_t> _lastFinders{};

    std::vector<MotionKind> _motionKinds{};

    std::vector<uint32_t> _stoppables{};

    std::vector<ContactPair> _stoppedPairs{};

    // Without a group, and of the objects.
    SpatialHash _spatialHash{};

    SpatialHash _groupedHash{};

    SpatialHash _selfHash{};

    std::vector<uint32_t> _selfParticles{};
};
