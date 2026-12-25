#pragma once

#include "DataStructures/SpatialHash.h"
#include "Physics/Contacts/CandidateContacts.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleRange.h"
#include "Threading/ThreadPool.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The particles of an object that is kept out of itself, and which of them are near a position.
 */
struct SelfObjectSearch {
    std::vector<uint32_t> Particles{};

    SpatialHash Hash{};

    /**
     * \brief See ParticleCollision::SelfDistance.
     */
    float SelfDistance{};

    /**
     * \brief How far from each other two particles that may come too close in the step can be, in meters.
     */
    float SearchRadius{};
};

/**
 * \brief Finds the pairs of particles of the same object that may come too close to each other during a step.
 */
class SelfPairFinder {
public:
    /**
     * \brief Makes the finder.
     * \param threadPool The threads that share the search, null to do everything in the calling thread. It outlives the
     *  finder.
     */
    explicit SelfPairFinder(ThreadPool* threadPool = nullptr);

    /**
     * \brief Adds the pairs of a step, before it begins.
     * \param particles The particles, where they are when the step begins.
     * \param selfObjects The objects whose particles have a ParticleCollision::SelfDistance.
     * \param substeps How many parts the step is divided in.
     * \param pairs Where the pairs are added, each once, with how far apart its particles are kept.
     */
    void Find(const ParticleArrays& particles, std::span<const ParticleRange> selfObjects, uint32_t substeps, std::vector<CandidatePair>& pairs);

private:
    // The pairs of the particles from begin to end, excluded, counted over all the objects, one after the other.
    void _findInChunk(const ParticleArrays& particles, std::size_t begin, std::size_t end, std::vector<CandidatePair>& pairs) const;

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    std::vector<SelfObjectSearch> _objects{};

    // How many particles there are in the objects before each, and in all.
    std::vector<std::size_t> _firstParticles{};

    // Scratch memory: the pairs of each chunk of particles.
    std::vector<std::vector<CandidatePair>> _chunkPairs{};
};
