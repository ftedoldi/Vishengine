#pragma once

#include "Core/ThreadPool.h"
#include "DataStructures/SpatialHash.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleRange.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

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
    void Find(const ParticleArrays& particles, std::span<const ParticleRange> selfObjects, uint32_t substeps, std::vector<ContactPair>& pairs);

private:
    // The particles of an object, and which of them are near a position.
    struct ObjectSearch {
        std::vector<uint32_t> Particles{};

        SpatialHash Hash{};

        float SelfDistance{};

        // How far two particles that may come too close in the step can be.
        float Reach{};
    };

    void _buildSearches(const ParticleArrays& particles, std::span<const ParticleRange> selfObjects, uint32_t substeps);

    // The ones after it in the object that may come too close to it.
    static void _findPartners(const ParticleArrays& particles, const ObjectSearch& object, uint32_t particle, std::vector<ContactPair>& pairs);

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    std::vector<ObjectSearch> _objects{};

    // How many particles there are in the objects before each, and in all.
    std::vector<std::size_t> _firstParticles{};

    // Scratch memory: the pairs of each chunk of particles.
    std::vector<std::vector<ContactPair>> _chunkPairs{};
};
