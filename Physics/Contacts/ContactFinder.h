#pragma once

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
    // The ones that touch if nothing stops them.
    void _findStraightPairs(const SearchedParticles& searched);

    void _addStraightPair(const SearchedParticles& searched, uint32_t firstIndex, uint32_t secondIndex);

    // The ones that touch only if one of the two is stopped.
    void _findStoppedPairs(const SearchedParticles& searched);

    // If they are such a pair.
    void _addStoppedPair(const SearchedParticles& searched, uint32_t firstIndex, uint32_t secondIndex);

    std::vector<ContactPair> _pairs{};

    ContactCandidates _candidates{};

    StoppableParticles _stoppables{};

    ParticlePaths _paths{};

    SelfPairFinder _selfPairFinder{};

    // The last search that found each particle: one with several points is found several times.
    std::vector<uint32_t> _lastSearches{};

    // Scratch memory of _findStoppedPairs(): the same pair may be there more than once.
    std::vector<ContactPair> _stoppedPairs{};
};
