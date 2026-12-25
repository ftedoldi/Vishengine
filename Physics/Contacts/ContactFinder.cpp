#include "ContactFinder.h"

#include "Math/Geometry.h"
#include "Physics/Particles/GravityLimits.h"
#include "Threading/ThreadUtils.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <utility>

namespace {

// Particles that a single task searches from: enough to make up for the cost of starting it. See "Several threads" in Docs/Physics.md.
constexpr std::size_t StraightChunkSize{64};

constexpr std::size_t StoppedChunkSize{16};

// Each has its own list of the particles it found: not too many, however many particles there are.
constexpr std::size_t MaxChunks{64};

std::size_t FindChunkSize(const std::size_t count, const std::size_t smallest) {
    return std::max(smallest, (count + MaxChunks - 1) / MaxChunks);
}

// The first particle is read once for all the others. Of these only what is needed is read, where it is: copying one first is slower.

// Between the centers of two particles that touch.
float FindTouchingDistance(const CandidateParticles& candidates, const MovingParticle& first, const uint32_t secondIndex) {
    return first.Radius + candidates.Radii[candidates.Places[secondIndex]] + 2.f * candidates.Slack;
}

// Not two particles of the same group, nor two that nothing moves.
bool CanCollide(const CandidateParticles& candidates, const MovingParticle& first, const uint32_t secondIndex) {
    const auto second{candidates.Places[secondIndex]};
    return (first.Group == 0 || first.Group != candidates.Groups[second]) && first.InverseMass + candidates.InverseMasses[second] != 0.f;
}

// At some moment of the step, if nothing stops them. Inline, as nearly all the time of the search is here.
inline bool TouchGoingStraight(const CandidateParticles& candidates, const MovingParticle& first, const uint32_t secondIndex) {
    const auto touching{FindTouchingDistance(candidates, first, secondIndex)};
    const auto touchingSquared{touching * touching};
    // Around the second, not in world coordinates, so that it stays exact far from the origin.
    const auto difference{first.Position - candidates.Positions[candidates.Places[secondIndex]]};
    const auto motion{first.Motion - candidates.Motions[secondIndex]};
    // A cheap rejection: (touching + |motion|)^2 <= 2 (touching^2 + |motion|^2).
    return glm::dot(difference, difference) <= 2.f * (touchingSquared + glm::dot(motion, motion)) &&
           Math::FindSquaredDistanceToSegment(glm::vec3{0.f}, difference, motion) <= touchingSquared;
}

// When either is stopped at any moment of the step, or neither.
bool MayTouch(const CandidateParticles& candidates, const MovingParticle& first, const uint32_t secondIndex) {
    return Math::FindDistanceBetweenSegments(first.Position, first.Motion, candidates.Positions[candidates.Places[secondIndex]], candidates.Motions[secondIndex]) <=
           FindTouchingDistance(candidates, first, secondIndex);
}

// Adds the pair if it touches only when one of the two is stopped, and the second particle if the first may stop it.
void AddStoppedPair(const CandidateParticles& candidates, const uint32_t firstIndex, const uint32_t secondIndex, std::vector<CandidatePair>& pairs,
                    std::vector<uint32_t>& stoppables) {
    const auto first{candidates.Get(firstIndex)};
    if (!CanCollide(candidates, first, secondIndex) || !MayTouch(candidates, first, secondIndex)) {
        return;
    }
    // The other ones are already among the pairs.
    if (!TouchGoingStraight(candidates, first, secondIndex)) {
        const auto [smaller, larger]{std::minmax(candidates.Places[firstIndex], candidates.Places[secondIndex])};
        pairs.push_back({.First = smaller, .Second = larger});
    }
    // What runs into a particle that may be stopped may be stopped by it.
    stoppables.push_back(secondIndex);
}

}

ContactFinder::ContactFinder(ThreadPool* const threadPool) : _threadPool{threadPool}, _stoppables{threadPool}, _selfPairFinder{threadPool} {}

void ContactFinder::Find(const ParticleArrays& particles, const std::size_t usedEnd, const std::span<const FixedParticleMove> fixedParticleMoves,
                         const std::span<const ParticleRange> selfObjects, const MovingPlanes& planes, const MovingSolids& solids,
                         const ParticleSolverSettings& settings, const float deltaSeconds) {
    _pairs.clear();
    const auto slack{VE::GravityLimits::FindStepSlack(settings.Gravity, deltaSeconds)};
    if (const auto candidates{_candidateFinder.Choose(particles, usedEnd, fixedParticleMoves, slack, deltaSeconds)}; candidates.GetCount() > 1) {
        _stoppables.Find(candidates, planes, solids);
        _paths.Build(candidates);
        _findStraightPairs(candidates);
        _findStoppedPairs(candidates);
    }
    _selfPairFinder.Find(particles, selfObjects, settings.Substeps, _pairs);
}

CandidateContacts ContactFinder::GetFound() const {
    return {.Pairs = _pairs, .CollidingParticles = _candidateFinder.GetCollidingParticles()};
}

std::size_t ContactFinder::GetCandidateParticleCount() const {
    return _candidateFinder.GetCandidateParticleCount();
}

void ContactFinder::_findStraightPairs(const CandidateParticles& candidates) {
    const auto searchChunk{[&](const std::size_t begin, const std::size_t end, Findings& findings) {
        findings.Pairs.clear();
        findings.Stoppables.clear();
        if (_paths.HasSeveralPoints()) {
            findings.LastSearches.assign(candidates.GetCount(), 0);
        }
        for (auto index{begin}; index < end; ++index) {
            _searchStraight(candidates, static_cast<uint32_t>(index), findings);
        }
    }};
    const auto count{candidates.GetCount()};
    _join(candidates, VE::ThreadUtils::CollectFromChunks(_threadPool, count, FindChunkSize(count, StraightChunkSize), _findings, searchChunk), _pairs);
}

void ContactFinder::_searchStraight(const CandidateParticles& candidates, const uint32_t firstIndex, Findings& findings) const {
    const auto isFoundAgain{_paths.HasSeveralPoints()};
    const auto reach{_paths.GetStraightReach()};
    const auto search{firstIndex + 1};
    const auto first{candidates.Get(firstIndex)};
    const auto check{[&](const uint32_t secondIndex) {
        if (isFoundAgain && std::exchange(findings.LastSearches[secondIndex], search) == search) {
            return;
        }
        if (TouchGoingStraight(candidates, first, secondIndex) && CanCollide(candidates, first, secondIndex)) {
            _addStraightPair(candidates, firstIndex, secondIndex, findings);
        }
    }};
    for (const auto point : _paths.GetPoints(firstIndex)) {
        // Each pair once. Two without a group: from the first. One without and one of an object: from the latter.
        _paths.ForEachLooseNear(point, first.Radius + reach, [&](const uint32_t secondIndex) {
            if (first.Group != 0 || secondIndex > firstIndex) {
                check(secondIndex);
            }
        });
        // Among the objects: only from an object near another, from the first particle.
        if (candidates.NearObjects[firstIndex] != 0) {
            _paths.ForEachGroupedNear(point, first.Radius + reach, [&](const uint32_t secondIndex) {
                if (secondIndex > firstIndex && candidates.Groups[candidates.Places[secondIndex]] != first.Group) {
                    check(secondIndex);
                }
            });
        }
    }
}

void ContactFinder::_addStraightPair(const CandidateParticles& candidates, const uint32_t firstIndex, const uint32_t secondIndex, Findings& findings) const {
    findings.Pairs.push_back({.First = candidates.Places[firstIndex], .Second = candidates.Places[secondIndex]});
    // What is nearly still stops what runs into it.
    if (const auto isFirstStill{_stoppables.IsStill(firstIndex)}; isFirstStill != _stoppables.IsStill(secondIndex)) {
        findings.Stoppables.push_back(isFirstStill ? secondIndex : firstIndex);
    }
}

void ContactFinder::_findStoppedPairs(const CandidateParticles& candidates) {
    _stoppedPairs.clear();
    for (auto& findings : _findings) {
        findings.LastSearches.clear();
    }
    // In waves: the particles that a wave finds are the next one.
    for (auto waveBegin{0uz}; waveBegin < _stoppables.Get().size();) {
        const auto wave{_stoppables.Get().subspan(waveBegin)};
        const auto searchChunk{[&](const std::size_t begin, const std::size_t end, Findings& findings) {
            findings.Pairs.clear();
            findings.Stoppables.clear();
            // It fills them with 0 only the first time: no two waves have a search in common.
            findings.LastSearches.resize(candidates.GetCount(), 0);
            for (auto i{begin}; i < end; ++i) {
                _searchStopped(candidates, wave[i], static_cast<uint32_t>(waveBegin + i + 1), findings);
            }
        }};
        const auto chunks{VE::ThreadUtils::CollectFromChunks(_threadPool, wave.size(), FindChunkSize(wave.size(), StoppedChunkSize), _findings, searchChunk)};
        waveBegin += wave.size();
        _join(candidates, chunks, _stoppedPairs);
    }
    const auto byParticles{[](const CandidatePair& pair) { return std::pair{pair.First, pair.Second}; }};
    std::ranges::sort(_stoppedPairs, {}, byParticles);
    const auto repeated{std::ranges::unique(_stoppedPairs, {}, byParticles)};
    _pairs.insert(_pairs.end(), _stoppedPairs.begin(), repeated.begin());
}

void ContactFinder::_searchStopped(const CandidateParticles& candidates, const uint32_t firstIndex, const uint32_t search, Findings& findings) const {
    // Never with a still particle: is there another one that moves?
    const auto isGrouped{candidates.IsGrouped(firstIndex)};
    const auto searchesLoose{_stoppables.GetMovingLooseCount() > (isGrouped ? 0u : 1u)};
    const auto searchesGrouped{(!isGrouped || candidates.NearObjects[firstIndex] != 0) && _stoppables.GetMovingGroupedCount() > (isGrouped ? 1u : 0u)};
    if (!searchesLoose && !searchesGrouped) {
        return;
    }
    const auto check{[&](const uint32_t secondIndex) {
        if (secondIndex != firstIndex && !_stoppables.IsStill(secondIndex) && std::exchange(findings.LastSearches[secondIndex], search) != search) {
            AddStoppedPair(candidates, firstIndex, secondIndex, findings.Pairs, findings.Stoppables);
        }
    }};
    const auto distance{candidates.Get(firstIndex).Radius + _paths.GetStoppedReach()};
    _paths.ForEachStoppedPlace(firstIndex, [&](const glm::vec3 place) {
        if (searchesLoose) {
            _paths.ForEachLooseNear(place, distance, check);
        }
        if (searchesGrouped) {
            _paths.ForEachGroupedNear(place, distance, check);
        }
    });
}

void ContactFinder::_join(const CandidateParticles& candidates, const std::span<const Findings> chunks, std::vector<CandidatePair>& pairs) {
    for (const auto& findings : chunks) {
        pairs.insert(pairs.end(), findings.Pairs.begin(), findings.Pairs.end());
        for (const auto index : findings.Stoppables) {
            _stoppables.Add(candidates, index);
        }
    }
}
