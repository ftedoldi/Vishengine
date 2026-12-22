#include "ContactFinder.h"

#include "DataStructures/Plane.h"
#include "Math/Geometry.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Particles/GravityLimits.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace {

// In radii of the largest particle. Closer: more points. Further: larger cells.
constexpr float SampleSpacingInRadii{1.f};

// Of the path of a particle. Beyond them they are further apart.
constexpr uint32_t MaxSamples{256};

// Of where a stopped particle goes back to, for each point of its path.
constexpr uint32_t MaxCommonSamples{8};

// Less than this in a step, in radii of the largest particle: still.
constexpr float StillTravelInRadii{0.25f};

}

void ContactFinder::Find(const ParticleArrays& particles, const std::size_t usedEnd, const std::span<const FixedParticleMove> fixedParticleMoves,
                         const std::span<const ParticleRange> selfObjects, const MovingPlanes& planes, const MovingSolids& solids,
                         const ParticleSolverSettings& settings, const float deltaSeconds) {
    _pairs.clear();
    _findParticlePairs(particles, usedEnd, fixedParticleMoves, planes, solids, settings, deltaSeconds);
    _findSelfPairs(particles, selfObjects, settings.Substeps);
}

#pragma region Getters

FoundContacts ContactFinder::GetFound() const {
    return {.Pairs = _pairs, .CollidingParticles = _collidingParticles};
}

std::size_t ContactFinder::GetSearchedParticleCount() const {
    return _searchedParticles.size();
}

#pragma endregion

void ContactFinder::_findParticlePairs(const ParticleArrays& particles, const std::size_t usedEnd, const std::span<const FixedParticleMove> fixedParticleMoves,
                                       const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, const float deltaSeconds) {
    _step = {};
    _searchedParticles.clear();
    _collectMotions(particles, usedEnd, fixedParticleMoves, deltaSeconds);
    if (_collidingParticles.size() < 2) {
        return;
    }
    _step.Slack = VE::GravityLimits::FindStepSlack(settings.Gravity, deltaSeconds);

    // From here on, only the particles that are searched.
    _chooseSearchedParticles(particles);
    if (_searchedParticles.size() < 2) {
        return;
    }
    _classifyMotions(particles, planes, solids);
    _findCommonMotion(particles);
    _samplePaths(particles);
    _findStraightPairs(particles);
    _findStoppedPairs(particles);
}

void ContactFinder::_collectMotions(const ParticleArrays& particles, const std::size_t usedEnd, const std::span<const FixedParticleMove> fixedParticleMoves,
                                    const float deltaSeconds) {
    _collidingParticles.clear();
    _stepMotions.clear();
    for (auto i{0uz}; i < usedEnd; ++i) {
        if (particles.Radii[i] > 0.f) {
            _collidingParticles.push_back(static_cast<uint32_t>(i));
            _stepMotions.push_back(particles.Velocities[i] * deltaSeconds);
            _step.MaxRadius = std::max(_step.MaxRadius, particles.Radii[i]);
        }
    }
    // A fixed particle that is moved goes where it is put. (The colliding particles are in the order of their indices.)
    for (const auto& [particle, start, target] : fixedParticleMoves) {
        if (particles.Radii[particle] > 0.f) {
            const auto index{std::ranges::lower_bound(_collidingParticles, particle) - _collidingParticles.begin()};
            _stepMotions[index] = target - start;
        }
    }
}

void ContactFinder::_chooseSearchedParticles(const ParticleArrays& particles) {
    // Where a particle may be during the step, and touch another one.
    const auto sweptBoxOf{[&](const uint32_t index) {
        const auto particle{_collidingParticles[index]};
        const auto start{particles.Positions[particle]};
        const auto end{start + _stepMotions[index]};
        const glm::vec3 margin{particles.Radii[particle] + _step.Slack};
        return Box{glm::min(start, end) - margin, glm::max(start, end) + margin};
    }};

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
        _sweptObjects.back().Bounds.Grow(sweptBoxOf(index));
    }
    _searchedParticles.clear();
    _searchesGrouped.clear();
    if (!hasGrouped) {
        _searchedParticles = _collidingParticles;
        _searchesGrouped.assign(_collidingParticles.size(), 0);
        return;
    }

    // Sort and sweep along X.
    _objectOrder.resize(_sweptObjects.size());
    std::ranges::iota(_objectOrder, 0u);
    std::ranges::sort(_objectOrder, {}, [&](const uint32_t object) { return _sweptObjects[object].Bounds.Min.x; });
    const auto meet{[](SweptObject& object, const SweptObject& other) {
        if (object.IsGrouped) {
            object.Partners.Grow(other.Bounds);
            object.MeetsGrouped = object.MeetsGrouped || other.IsGrouped;
        }
    }};
    for (auto a{0uz}; a < _objectOrder.size(); ++a) {
        auto& first{_sweptObjects[_objectOrder[a]]};
        for (auto b{a + 1}; b < _objectOrder.size() && _sweptObjects[_objectOrder[b]].Bounds.Min.x <= first.Bounds.Max.x; ++b) {
            auto& second{_sweptObjects[_objectOrder[b]]};
            if ((first.IsGrouped || second.IsGrouped) && first.Bounds.Intersect(second.Bounds)) {
                meet(first, second);
                meet(second, first);
            }
        }
    }

    // All the particles without a group are searched; the ones of an object only where another object is.
    for (const auto& object : _sweptObjects) {
        for (auto index{object.First}; index < object.First + object.Count; ++index) {
            if (object.IsGrouped && !sweptBoxOf(index).Intersect(object.Partners)) {
                continue;
            }
            _stepMotions[_searchedParticles.size()] = _stepMotions[index];
            _searchedParticles.push_back(_collidingParticles[index]);
            _searchesGrouped.push_back(object.MeetsGrouped ? 1 : 0);
        }
    }
    _stepMotions.resize(_searchedParticles.size());
}

void ContactFinder::_classifyMotions(const ParticleArrays& particles, const MovingPlanes& planes, const MovingSolids& solids) {
    // Stoppable: a plane or a nearly still particle is on its way.
    const auto count{static_cast<uint32_t>(_searchedParticles.size())};
    _step.StillTravel = StillTravelInRadii * _step.MaxRadius;
    _motionKinds.resize(count);
    _stoppables.clear();
    for (uint32_t index{0}; index < count; ++index) {
        const auto& motion{_stepMotions[index]};
        _motionKinds[index] = glm::dot(motion, motion) > _step.StillTravel * _step.StillTravel ? MotionKind::Fast : MotionKind::Still;
        if (_motionKinds[index] == MotionKind::Still) {
            continue;
        }
        ++(_isGrouped(particles, index) ? _step.MovingGroupedCount : _step.MovingLooseCount);
        if (particles.InverseMasses[_searchedParticles[index]] == 0.f) {
            continue;
        }
        const auto radius{particles.Radii[_searchedParticles[index]]};
        // Does its path reach a plane, where the plane is now or where it will be?
        const auto reachesAPlane{[&](const Plane& plane) {
            const auto start{glm::dot(plane.Normal, _positionOf(particles, index))};
            return std::min(start, start + glm::dot(plane.Normal, motion)) + plane.Distance < radius + _step.Slack;
        }};
        // Or a solid, anywhere on its own way?
        const auto reachesASolid{[&] {
            const auto solidsNow{solids.Get()};
            const auto targets{solids.GetTargets()};
            for (auto solid{0uz}; solid < solidsNow.size(); ++solid) {
                const auto closest{Math::FindDistanceBetweenSegments(_positionOf(particles, index), motion, solidsNow[solid].Position,
                                                                     targets[solid].Position - solidsNow[solid].Position)};
                if (closest < FindReach(solidsNow[solid]) + radius + _step.Slack) {
                    return true;
                }
            }
            return false;
        }};
        if (std::ranges::any_of(planes.Get(), reachesAPlane) || std::ranges::any_of(planes.GetTargets(), reachesAPlane) || reachesASolid()) {
            _motionKinds[index] = MotionKind::Stoppable;
            _stoppables.push_back(index);
        }
    }
}

void ContactFinder::_findCommonMotion(const ParticleArrays& particles) {
    // The median of each coordinate, of the particles without a group when there are any. See Docs/Physics.md.
    _sortedMotions.clear();
    for (uint32_t index{0}; index < _searchedParticles.size(); ++index) {
        if (!_isGrouped(particles, index)) {
            _sortedMotions.push_back(_stepMotions[index]);
        }
    }
    if (_sortedMotions.empty()) {
        _sortedMotions = _stepMotions;
    }
    const auto middle{_sortedMotions.begin() + static_cast<std::ptrdiff_t>(_sortedMotions.size() / 2)};
    for (glm::length_t axis{0}; axis < 3; ++axis) {
        std::ranges::nth_element(_sortedMotions, middle, {}, [axis](const glm::vec3 motion) { return motion[axis]; });
        _step.CommonMotion[axis] = (*middle)[axis];
    }
}

void ContactFinder::_samplePaths(const ParticleArrays& particles) {
    const auto count{static_cast<uint32_t>(_searchedParticles.size())};
    // How many points along a path of this length, and how far from the nearest of them a point of the path can be.
    const auto spacing{SampleSpacingInRadii * _step.MaxRadius};
    const auto sampleCountFor{[&](const float travel) {
        const auto wanted{std::ceil(travel / spacing)};
        return wanted < static_cast<float>(MaxSamples) ? std::max(static_cast<uint32_t>(wanted), 1u) : MaxSamples;
    }};

    // A point for a slow particle, several along the path of a fast one, seen by who goes as most do.
    _samplePositions.clear();
    _sampleOwners.clear();
    _looseSamples.clear();
    _groupedSamples.clear();
    _firstSamples.resize(count + 1);
    auto maxHalfSpacing{0.f};
    for (uint32_t index{0}; index < count; ++index) {
        _firstSamples[index] = static_cast<uint32_t>(_samplePositions.size());
        const auto motion{_stepMotions[index] - _step.CommonMotion};
        const auto travel{glm::length(motion)};
        const auto sampleCount{sampleCountFor(travel)};
        maxHalfSpacing = std::max(maxHalfSpacing, travel / static_cast<float>(2 * sampleCount));
        auto& samples{_isGrouped(particles, index) ? _groupedSamples : _looseSamples};
        for (uint32_t sample{0}; sample < sampleCount; ++sample) {
            samples.push_back(static_cast<uint32_t>(_samplePositions.size()));
            _samplePositions.push_back(_positionOf(particles, index) + motion * ((static_cast<float>(sample) + 0.5f) / static_cast<float>(sampleCount)));
            _sampleOwners.push_back(index);
        }
    }
    _firstSamples[count] = static_cast<uint32_t>(_samplePositions.size());
    _step.HasPaths = _samplePositions.size() > count;

    // A stopped particle goes back by what most do: its points are along that too.
    const auto commonTravel{glm::length(_step.CommonMotion)};
    _step.CommonSampleCount = commonTravel > _step.StillTravel ? std::min(sampleCountFor(2.f * commonTravel), MaxCommonSamples) : 0u;
    const auto commonReach{_step.CommonSampleCount > 0 ? commonTravel / static_cast<float>(2 * _step.CommonSampleCount) : commonTravel};

    // Two particles that touch going straight are within half a spacing of a point each.
    _step.StraightReach = _step.MaxRadius + 2.f * maxHalfSpacing + 2.f * _step.Slack;
    _step.Reach = _step.StraightReach + commonReach;
    _spatialHash.Build(_samplePositions, _looseSamples, _step.MaxRadius + _step.Reach);
    _groupedHash.Build(_samplePositions, _groupedSamples, _step.MaxRadius + _step.Reach);
}

void ContactFinder::_findStraightPairs(const ParticleArrays& particles) {
    const auto count{static_cast<uint32_t>(_searchedParticles.size())};
    _lastFinders.assign(count, 0);
    // Local copies: the compiler cannot keep a member in a register while a vector of the same type, as _lastFinders, is written.
    const auto hasPaths{_step.HasPaths};
    const auto slack{_step.Slack};
    const auto straightReach{_step.StraightReach};
    auto pass{_step.Pass};

    // Each pair once.
    for (uint32_t firstIndex{0}; firstIndex < count; ++firstIndex) {
        ++pass;
        const auto firstPosition{_positionOf(particles, firstIndex)};
        const auto firstMotion{_stepMotions[firstIndex]};
        const auto firstRadius{particles.Radii[_searchedParticles[firstIndex]]};
        const auto firstGroup{particles.Groups[_searchedParticles[firstIndex]]};
        const auto found{[&](const uint32_t secondIndex) {
            if (hasPaths) {
                if (_lastFinders[secondIndex] == pass) {
                    return;
                }
                _lastFinders[secondIndex] = pass;
            }
            const auto touching{firstRadius + particles.Radii[_searchedParticles[secondIndex]] + 2.f * slack};
            const auto difference{firstPosition - _positionOf(particles, secondIndex)};
            const auto motion{firstMotion - _stepMotions[secondIndex]};
            // A cheap rejection: (touching + |motion|)^2 <= 2 (touching^2 + |motion|^2).
            const auto touchingSquared{touching * touching};
            if (glm::dot(difference, difference) > 2.f * (touchingSquared + glm::dot(motion, motion)) ||
                Math::FindSquaredDistanceToSegment(glm::vec3{0.f}, difference, motion) > touchingSquared || !_canCollide(particles, firstIndex, secondIndex)) {
                return;
            }
            _pairs.push_back({.First = _searchedParticles[firstIndex], .Second = _searchedParticles[secondIndex]});
            if (_motionKinds[secondIndex] == MotionKind::Still) {
                _makeStoppable(particles, firstIndex);
            }
            if (_motionKinds[firstIndex] == MotionKind::Still) {
                _makeStoppable(particles, secondIndex);
            }
        }};
        for (auto sample{_firstSamples[firstIndex]}; sample < _firstSamples[firstIndex + 1]; ++sample) {
            // Two without a group: from the first. One without and one of an object: from the latter.
            _spatialHash.ForEachNear(_samplePositions[sample], firstRadius + straightReach, [&](const uint32_t otherSample) {
                const auto secondIndex{hasPaths ? _sampleOwners[otherSample] : otherSample};
                if (firstGroup != 0 || secondIndex > firstIndex) {
                    found(secondIndex);
                }
            });
            // Among the objects: only from an object near another, from the first particle.
            if (firstGroup != 0 && _searchesGrouped[firstIndex] != 0) {
                _groupedHash.ForEachNear(_samplePositions[sample], firstRadius + straightReach, [&](const uint32_t otherSample) {
                    const auto secondIndex{hasPaths ? _sampleOwners[otherSample] : otherSample};
                    if (secondIndex > firstIndex && particles.Groups[_searchedParticles[secondIndex]] != firstGroup) {
                        found(secondIndex);
                    }
                });
            }
        }
    }
    _step.Pass = pass;
}

void ContactFinder::_findStoppedPairs(const ParticleArrays& particles) {
    const auto commonMotion{_step.CommonMotion};
    const auto commonSampleCount{_step.CommonSampleCount};
    // A local copy, as in _findStraightPairs().
    auto pass{_step.Pass};

    // The pairs that touch only if one of the two is stopped. Never with a still particle.
    _stoppedPairs.clear();
    for (auto next{0uz}; next < _stoppables.size(); ++next) {
        const auto firstIndex{_stoppables[next]};
        const auto isGrouped{_isGrouped(particles, firstIndex)};
        const auto searchesLoose{_step.MovingLooseCount > (isGrouped ? 0u : 1u)};
        const auto searchesGrouped{(!isGrouped || _searchesGrouped[firstIndex] != 0) && _step.MovingGroupedCount > (isGrouped ? 1u : 0u)};
        if (!searchesLoose && !searchesGrouped) {
            continue;
        }
        ++pass;
        const auto visit{[&](const uint32_t sample) {
            const auto secondIndex{_sampleOwners[sample]};
            // Each once in a pass, also when several of its points are near.
            if (secondIndex == firstIndex || _motionKinds[secondIndex] == MotionKind::Still || _lastFinders[secondIndex] == pass) {
                return;
            }
            _lastFinders[secondIndex] = pass;
            if (!_canCollide(particles, firstIndex, secondIndex)) {
                return;
            }
            const auto closest{Math::FindDistanceBetweenSegments(_positionOf(particles, firstIndex), _stepMotions[firstIndex],
                                                                 _positionOf(particles, secondIndex), _stepMotions[secondIndex])};
            if (closest > _touchingDistance(particles, firstIndex, secondIndex)) {
                return;
            }
            // The other ones are already among the pairs.
            if (!_touchGoingStraight(particles, firstIndex, secondIndex)) {
                const auto [first, second]{std::minmax(_searchedParticles[firstIndex], _searchedParticles[secondIndex])};
                _stoppedPairs.push_back({.First = first, .Second = second});
            }
            // What runs into a particle that may be stopped may be stopped by it.
            _makeStoppable(particles, secondIndex);
        }};
        const auto distance{particles.Radii[_searchedParticles[firstIndex]] + _step.Reach};
        const auto lookAround{[&](const glm::vec3 position) {
            if (searchesLoose) {
                _spatialHash.ForEachNear(position, distance, visit);
            }
            if (searchesGrouped) {
                _groupedHash.ForEachNear(position, distance, visit);
            }
        }};
        // If stopped at an earlier moment: on its path until then, going back by what most do after.
        const auto start{_positionOf(particles, firstIndex)};
        const auto motion{_stepMotions[firstIndex] - commonMotion};
        const auto sampleCount{_firstSamples[firstIndex + 1] - _firstSamples[firstIndex]};
        for (uint32_t sample{0}; sample < sampleCount; ++sample) {
            const auto along{(static_cast<float>(sample) + 0.5f) / static_cast<float>(sampleCount)};
            lookAround(start + motion * along);
            for (uint32_t commonSample{0}; commonSample < commonSampleCount; ++commonSample) {
                const auto back{(static_cast<float>(commonSample) + 0.5f) / static_cast<float>(commonSampleCount)};
                if (along + back <= 1.f + 0.5f / static_cast<float>(sampleCount) + 0.5f / static_cast<float>(commonSampleCount)) {
                    lookAround(start + motion * along - commonMotion * back);
                }
            }
        }
    }
    _step.Pass = pass;
    const auto byParticles{[](const ContactPair& pair) { return std::pair{pair.First, pair.Second}; }};
    std::ranges::sort(_stoppedPairs, {}, byParticles);
    const auto repeated{std::ranges::unique(_stoppedPairs, {}, byParticles)};
    _pairs.insert(_pairs.end(), _stoppedPairs.begin(), repeated.begin());
}

void ContactFinder::_findSelfPairs(const ParticleArrays& particles, const std::span<const ParticleRange> selfObjects, const uint32_t substeps) {
    const auto& positions{particles.Positions};
    for (const auto [first, count] : selfObjects) {
        _selfParticles.resize(count);
        std::ranges::iota(_selfParticles, first);
        // See Docs/Physics.md.
        const auto selfDistance{particles.SelfDistances[first]};
        const auto reach{selfDistance * (1.f + VE::Particle::SelfTravelShare * static_cast<float>(substeps))};
        _selfHash.Build(positions, _selfParticles, reach);
        for (uint32_t i{0}; i < count; ++i) {
            const auto particle{first + i};
            _selfHash.ForEachNear(positions[particle], reach, [&](const uint32_t other) {
                // Each pair once, and not two that nothing moves.
                if (other <= particle || particles.InverseMasses[particle] + particles.InverseMasses[other] == 0.f) {
                    return;
                }
                // Not the ones next to each other at rest: what links them holds them.
                if (glm::distance(particles.RestPositions[particle], particles.RestPositions[other]) > selfDistance * VE::Particle::NextToEachOther &&
                    glm::distance(positions[particle], positions[other]) <= reach) {
                    _pairs.push_back({.First = particle, .Second = other, .Distance = selfDistance});
                }
            });
        }
    }
}

glm::vec3 ContactFinder::_positionOf(const ParticleArrays& particles, const uint32_t index) const {
    return particles.Positions[_searchedParticles[index]];
}

bool ContactFinder::_isGrouped(const ParticleArrays& particles, const uint32_t index) const {
    return particles.Groups[_searchedParticles[index]] != 0;
}

bool ContactFinder::_canCollide(const ParticleArrays& particles, const uint32_t firstIndex, const uint32_t secondIndex) const {
    const auto first{_searchedParticles[firstIndex]};
    const auto second{_searchedParticles[secondIndex]};
    return !(particles.Groups[first] != 0 && particles.Groups[first] == particles.Groups[second]) &&
           particles.InverseMasses[first] + particles.InverseMasses[second] != 0.f;
}

float ContactFinder::_touchingDistance(const ParticleArrays& particles, const uint32_t firstIndex, const uint32_t secondIndex) const {
    return particles.Radii[_searchedParticles[firstIndex]] + particles.Radii[_searchedParticles[secondIndex]] + 2.f * _step.Slack;
}

bool ContactFinder::_touchGoingStraight(const ParticleArrays& particles, const uint32_t firstIndex, const uint32_t secondIndex) const {
    // Around the second, not in world coordinates, so that it stays exact far from the origin.
    const auto touching{_touchingDistance(particles, firstIndex, secondIndex)};
    return Math::FindSquaredDistanceToSegment(glm::vec3{0.f}, _positionOf(particles, firstIndex) - _positionOf(particles, secondIndex),
                                              _stepMotions[firstIndex] - _stepMotions[secondIndex]) <= touching * touching;
}

void ContactFinder::_makeStoppable(const ParticleArrays& particles, const uint32_t index) {
    if (_motionKinds[index] == MotionKind::Fast && particles.InverseMasses[_searchedParticles[index]] > 0.f) {
        _motionKinds[index] = MotionKind::Stoppable;
        _stoppables.push_back(index);
    }
}
