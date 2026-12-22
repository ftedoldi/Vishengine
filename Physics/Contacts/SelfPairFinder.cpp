#include "SelfPairFinder.h"

#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

#include <numeric>

void SelfPairFinder::Find(const ParticleArrays& particles, const std::span<const ParticleRange> selfObjects, const uint32_t substeps, std::vector<ContactPair>& pairs) {
    const auto& positions{particles.Positions};
    for (const auto [first, count] : selfObjects) {
        _objectParticles.resize(count);
        std::ranges::iota(_objectParticles, first);
        // See Docs/Physics.md.
        const auto selfDistance{particles.SelfDistances[first]};
        const auto reach{selfDistance * (1.f + VE::Particle::SelfTravelShare * static_cast<float>(substeps))};
        _hash.Build(positions, _objectParticles, reach);
        for (const auto particle : _objectParticles) {
            _hash.ForEachNear(positions[particle], reach, [&](const uint32_t other) {
                // Each pair once, and not two that nothing moves.
                if (other <= particle || particles.InverseMasses[particle] + particles.InverseMasses[other] == 0.f) {
                    return;
                }
                // Not the ones next to each other at rest: what links them holds them.
                if (glm::distance(particles.RestPositions[particle], particles.RestPositions[other]) > selfDistance * VE::Particle::NextToEachOther &&
                    glm::distance(positions[particle], positions[other]) <= reach) {
                    pairs.push_back({.First = particle, .Second = other, .Distance = selfDistance});
                }
            });
        }
    }
}
