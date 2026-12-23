#include "SelfPairFinder.h"

#include "Core/ThreadUtils.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <numeric>

namespace {

// Particles that a single task searches from: enough to make up for the cost of starting it. See "Several threads" in Docs/Physics.md.
constexpr std::size_t SelfChunkSize{256};

}

SelfPairFinder::SelfPairFinder(ThreadPool* const threadPool) : _threadPool{threadPool} {}

void SelfPairFinder::Find(const ParticleArrays& particles, const std::span<const ParticleRange> selfObjects, const uint32_t substeps, std::vector<ContactPair>& pairs) {
    if (selfObjects.empty()) {
        return;
    }
    _buildSearches(particles, selfObjects, substeps);

    // Over the particles of all the objects, one after the other: a chunk may begin in the middle of an object.
    const auto searchChunk{[&](const std::size_t begin, const std::size_t end, std::vector<ContactPair>& chunkPairs) {
        chunkPairs.clear();
        auto object{std::ranges::upper_bound(_firstParticles, begin) - _firstParticles.begin() - 1};
        for (auto i{begin}; i < end; ++i) {
            while (i >= _firstParticles[object + 1]) {
                ++object;
            }
            _findPartners(particles, _objects[object], _objects[object].Particles[i - _firstParticles[object]], chunkPairs);
        }
    }};
    for (const auto& chunkPairs : VE::ThreadUtils::CollectFromChunks(_threadPool, _firstParticles.back(), SelfChunkSize, _chunkPairs, searchChunk)) {
        pairs.insert(pairs.end(), chunkPairs.begin(), chunkPairs.end());
    }
}

void SelfPairFinder::_buildSearches(const ParticleArrays& particles, const std::span<const ParticleRange> selfObjects, const uint32_t substeps) {
    _objects.resize(selfObjects.size());
    _firstParticles.assign(1, 0);
    for (const auto object : selfObjects) {
        _firstParticles.push_back(_firstParticles.back() + object.Count);
    }
    VE::ThreadUtils::ForEachChunk(_threadPool, selfObjects.size(), 1, [&](const std::size_t i, std::size_t) {
        auto& object{_objects[i]};
        object.Particles.resize(selfObjects[i].Count);
        std::ranges::iota(object.Particles, selfObjects[i].First);
        // See Docs/Physics.md.
        object.SelfDistance = particles.SelfDistances[selfObjects[i].First];
        object.Reach = object.SelfDistance * (1.f + VE::Particle::SelfTravelShare * static_cast<float>(substeps));
        object.Hash.Build(particles.Positions, object.Particles, object.Reach);
    });
}

void SelfPairFinder::_findPartners(const ParticleArrays& particles, const ObjectSearch& object, const uint32_t particle, std::vector<ContactPair>& pairs) {
    const auto& positions{particles.Positions};
    object.Hash.ForEachNear(positions[particle], object.Reach, [&](const uint32_t other) {
        // Each pair once, and not two that nothing moves.
        if (other <= particle || particles.InverseMasses[particle] + particles.InverseMasses[other] == 0.f) {
            return;
        }
        // Not the ones next to each other at rest: what links them holds them.
        if (glm::distance(particles.RestPositions[particle], particles.RestPositions[other]) > object.SelfDistance * VE::Particle::NextToEachOther &&
            glm::distance(positions[particle], positions[other]) <= object.Reach) {
            pairs.push_back({.First = particle, .Second = other, .Distance = object.SelfDistance});
        }
    });
}
