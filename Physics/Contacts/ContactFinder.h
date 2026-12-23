#pragma once

#include "Core/ThreadPool.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ContactCandidates.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Contacts/ParticlePaths.h"
#include "Physics/Contacts/SearchedParticles.h"
#include "Physics/Contacts/SelfPairFinder.h"
#include "Physics/Contacts/StoppableParticles.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolverSettings.h"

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
     * \brief Makes the finder.
     * \param threadPool The threads that share the search, null to do everything in the calling thread. It outlives the
     *  finder.
     */
    explicit ContactFinder(ThreadPool* threadPool = nullptr);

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

private:
    // What a chunk of particles finds, in the order it is found.
    struct Findings {
        std::vector<ContactPair> Pairs{};

        // The particles that what they touch may stop.
        std::vector<uint32_t> Stoppables{};

        // The last search of the chunk that found each particle: one with several points is found several times.
        std::vector<uint32_t> LastSearches{};
    };

    // The pairs that touch if nothing stops them.
    void _findStraightPairs(const SearchedParticles& searched);

    void _searchStraight(const SearchedParticles& searched, uint32_t firstIndex, Findings& findings) const;

    void _addStraightPair(const SearchedParticles& searched, uint32_t firstIndex, uint32_t secondIndex, Findings& findings) const;

    // The pairs that touch only if one of the two is stopped.
    void _findStoppedPairs(const SearchedParticles& searched);

    // search: not 0, and another one for each search of the same findings.
    void _searchStopped(const SearchedParticles& searched, uint32_t firstIndex, uint32_t search, Findings& findings) const;

    // If they are such a pair.
    static void _addStoppedPair(const SearchedParticles& searched, uint32_t firstIndex, uint32_t secondIndex, Findings& findings);

    // Adds what each chunk found, chunk after chunk.
    void _join(const SearchedParticles& searched, std::span<const Findings> chunks, std::vector<ContactPair>& pairs);

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    std::vector<ContactPair> _pairs{};

    ContactCandidates _candidates{};

    StoppableParticles _stoppables;

    ParticlePaths _paths{};

    SelfPairFinder _selfPairFinder;

    // Scratch memory of the shared loops.
    std::vector<Findings> _findings{};

    // Scratch memory of _findStoppedPairs(): the same pair may be there more than once.
    std::vector<ContactPair> _stoppedPairs{};
};
