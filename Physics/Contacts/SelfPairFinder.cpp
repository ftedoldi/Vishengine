#include "SelfPairFinder.h"

#include "Shaders/GlslShaders/Particles/ParticleConstants.h"
#include "Threading/ThreadUtils.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <numeric>

namespace {

// Particles that a single task searches from: enough to make up for the cost of starting it. See "Several threads" in Docs/Physics.md.
constexpr std::size_t SelfChunkSize{256};

void BuildSearch(const ParticleArrays& particles, const ParticleRange object, const uint32_t substeps, SelfObjectSearch& search) {
    search.Particles.resize(object.Count);
    std::ranges::iota(search.Particles, object.First);
    // How far they are kept, and how far the limit on their speed lets them go in the step.
    search.SelfDistance = particles.SelfDistances[object.First];
    search.SearchRadius = search.SelfDistance * (1.f + VE::Particle::SelfTravelShare * static_cast<float>(substeps));
    search.Hash.Build(particles.Positions, search.Particles, search.SearchRadius);
}

// Not two that nothing moves, nor the ones next to each other at rest: what links them holds them.
bool MayComeTooClose(const ParticleArrays& particles, const SelfObjectSearch& object, const uint32_t first, const uint32_t second) {
    return particles.InverseMasses[first] + particles.InverseMasses[second] != 0.f &&
           glm::distance(particles.RestPositions[first], particles.RestPositions[second]) > object.SelfDistance * VE::Particle::NextToEachOther &&
           glm::distance(particles.Positions[first], particles.Positions[second]) <= object.SearchRadius;
}

// The ones after the particle in the object, so that each pair is found once.
void FindPartners(const ParticleArrays& particles, const SelfObjectSearch& object, const uint32_t particle, std::vector<CandidatePair>& pairs) {
    object.Hash.ForEachNear(particles.Positions[particle], object.SearchRadius, [&](const uint32_t other) {
        if (other > particle && MayComeTooClose(particles, object, particle, other)) {
            pairs.push_back({.First = particle, .Second = other, .Distance = object.SelfDistance});
        }
    });
}

}

SelfPairFinder::SelfPairFinder(ThreadPool* const threadPool) : _threadPool{threadPool} {}

void SelfPairFinder::Find(const ParticleArrays& particles, const std::span<const ParticleRange> selfObjects, const uint32_t substeps,
                          std::vector<CandidatePair>& pairs) {
    if (selfObjects.empty()) {
        return;
    }
    _objects.resize(selfObjects.size());
    _firstParticles.assign(1, 0);
    for (const auto object : selfObjects) {
        _firstParticles.push_back(_firstParticles.back() + object.Count);
    }
    VE::ThreadUtils::ForEachChunk(_threadPool, selfObjects.size(), 1,
                                  [&](const std::size_t i, std::size_t) { BuildSearch(particles, selfObjects[i], substeps, _objects[i]); });

    const auto searchChunk{[&](const std::size_t begin, const std::size_t end, std::vector<CandidatePair>& chunkPairs) {
        chunkPairs.clear();
        _findInChunk(particles, begin, end, chunkPairs);
    }};
    for (const auto& chunkPairs : VE::ThreadUtils::CollectFromChunks(_threadPool, _firstParticles.back(), SelfChunkSize, _chunkPairs, searchChunk)) {
        pairs.insert(pairs.end(), chunkPairs.begin(), chunkPairs.end());
    }
}

void SelfPairFinder::_findInChunk(const ParticleArrays& particles, const std::size_t begin, const std::size_t end, std::vector<CandidatePair>& pairs) const {
    // A chunk may begin in the middle of an object.
    auto object{static_cast<std::size_t>(std::ranges::upper_bound(_firstParticles, begin) - _firstParticles.begin()) - 1};
    for (auto i{begin}; i < end; ++i) {
        while (i >= _firstParticles[object + 1]) {
            ++object;
        }
        FindPartners(particles, _objects[object], _objects[object].Particles[i - _firstParticles[object]], pairs);
    }
}
