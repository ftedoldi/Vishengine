#pragma once

#include "DataStructures/SpatialHash.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleRange.h"

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Finds the pairs of particles of the same object that may come too close to each other during a step.
 */
class SelfPairFinder {
public:
    /**
     * \brief Adds the pairs of a step, before it begins.
     * \param particles The particles, where they are when the step begins.
     * \param selfObjects The objects whose particles have a ParticleCollision::SelfDistance.
     * \param substeps How many parts the step is divided in.
     * \param pairs Where the pairs are added, each once, with how far apart its particles are kept.
     */
    void Find(const ParticleArrays& particles, std::span<const ParticleRange> selfObjects, uint32_t substeps, std::vector<ContactPair>& pairs);

private:
    // Of an object at a time.
    SpatialHash _hash{};

    std::vector<uint32_t> _objectParticles{};
};
