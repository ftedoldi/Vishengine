#include "ContactCandidates.h"

#include <glm/common.hpp>

#include <algorithm>
#include <numeric>

SearchedParticles ContactCandidates::Choose(const ParticleArrays& particles, const std::size_t usedEnd, const std::span<const FixedParticleMove> fixedParticleMoves,
                                            const float slack, const float deltaSeconds) {
    _searchedParticles.clear();
    _nearObjects.clear();
    const auto maxRadius{_collectMotions(particles, usedEnd, fixedParticleMoves, deltaSeconds)};
    if (_collidingParticles.size() > 1) {
        if (_sweepObjects(particles, slack)) {
            _findPartners();
            _keepParticlesNearPartners(particles, slack);
        } else {
            _searchedParticles = _collidingParticles;
            _nearObjects.assign(_collidingParticles.size(), 0);
        }
    }
    return {.Places = _searchedParticles,
            .Positions = particles.Positions,
            .Radii = particles.Radii,
            .InverseMasses = particles.InverseMasses,
            .Groups = particles.Groups,
            .Motions = _motions,
            .NearObjects = _nearObjects,
            .MaxRadius = maxRadius,
            .Slack = slack};
}

std::span<const uint32_t> ContactCandidates::GetCollidingParticles() const {
    return _collidingParticles;
}

std::size_t ContactCandidates::GetSearchedParticleCount() const {
    return _searchedParticles.size();
}

void ContactCandidates::SweptObject::Meet(const SweptObject& other) {
    if (IsGrouped) {
        Partners.Grow(other.Bounds);
        MeetsGrouped = MeetsGrouped || other.IsGrouped;
    }
}

float ContactCandidates::_collectMotions(const ParticleArrays& particles, const std::size_t usedEnd, const std::span<const FixedParticleMove> fixedParticleMoves,
                                         const float deltaSeconds) {
    _collidingParticles.clear();
    _motions.clear();
    auto maxRadius{0.f};
    for (auto i{0uz}; i < usedEnd; ++i) {
        if (particles.Radii[i] > 0.f) {
            _collidingParticles.push_back(static_cast<uint32_t>(i));
            _motions.push_back(particles.Velocities[i] * deltaSeconds);
            maxRadius = std::max(maxRadius, particles.Radii[i]);
        }
    }
    // A fixed particle that is moved goes where it is put. (The colliding particles are in the order of their indices.)
    for (const auto& [particle, start, target] : fixedParticleMoves) {
        if (particles.Radii[particle] > 0.f) {
            const auto index{std::ranges::lower_bound(_collidingParticles, particle) - _collidingParticles.begin()};
            _motions[index] = target - start;
        }
    }
    return maxRadius;
}

bool ContactCandidates::_sweepObjects(const ParticleArrays& particles, const float slack) {
    // The particles added together are an object, with its group. Consecutive ones without a group count as one object here.
    _sweptObjects.clear();
    auto hasGrouped{false};
    for (uint32_t index{0}; index < _collidingParticles.size(); ++index) {
        const auto group{particles.Groups[_collidingParticles[index]]};
        if (index == 0 || group != particles.Groups[_collidingParticles[index - 1]]) {
            _sweptObjects.push_back({.Bounds = Box::Empty(), .Partners = Box::Empty(), .First = index, .Count = 0, .IsGrouped = group != 0});
            hasGrouped = hasGrouped || group != 0;
        }
        ++_sweptObjects.back().Count;
        _sweptObjects.back().Bounds.Grow(_sweptBoxOf(particles, index, slack));
    }
    return hasGrouped;
}

void ContactCandidates::_findPartners() {
    // Sort and sweep along X.
    _objectOrder.resize(_sweptObjects.size());
    std::ranges::iota(_objectOrder, 0u);
    std::ranges::sort(_objectOrder, {}, [&](const uint32_t object) { return _sweptObjects[object].Bounds.Min.x; });
    for (auto a{0uz}; a < _objectOrder.size(); ++a) {
        auto& first{_sweptObjects[_objectOrder[a]]};
        for (auto b{a + 1}; b < _objectOrder.size() && _sweptObjects[_objectOrder[b]].Bounds.Min.x <= first.Bounds.Max.x; ++b) {
            auto& second{_sweptObjects[_objectOrder[b]]};
            if ((first.IsGrouped || second.IsGrouped) && first.Bounds.Intersect(second.Bounds)) {
                first.Meet(second);
                second.Meet(first);
            }
        }
    }
}

void ContactCandidates::_keepParticlesNearPartners(const ParticleArrays& particles, const float slack) {
    // All the particles without a group are searched; the ones of an object only where another object is.
    for (const auto& object : _sweptObjects) {
        for (auto index{object.First}; index < object.First + object.Count; ++index) {
            if (object.IsGrouped && !_sweptBoxOf(particles, index, slack).Intersect(object.Partners)) {
                continue;
            }
            _motions[_searchedParticles.size()] = _motions[index];
            _searchedParticles.push_back(_collidingParticles[index]);
            _nearObjects.push_back(object.MeetsGrouped ? 1 : 0);
        }
    }
    _motions.resize(_searchedParticles.size());
}

Box ContactCandidates::_sweptBoxOf(const ParticleArrays& particles, const uint32_t index, const float slack) const {
    const auto particle{_collidingParticles[index]};
    const auto start{particles.Positions[particle]};
    const auto end{start + _motions[index]};
    const glm::vec3 margin{particles.Radii[particle] + slack};
    return {glm::min(start, end) - margin, glm::max(start, end) + margin};
}
