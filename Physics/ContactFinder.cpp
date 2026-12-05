#include "ContactFinder.h"

#include "Math/Geometry.h"
#include "Physics/ParticleConstants.h"
#include "Physics/Solid.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace {

// How far apart the points of the path of a fast particle are put in the SpatialHash, in radii of the largest particle. Closer: more
// points for each fast particle. Further: larger cells, and every particle finds more of the ones it will not touch.
constexpr float SampleSpacingInRadii{1.f};

// Of the path of a particle. One that goes further than these cover has them further apart: the cells grow, the pairs are still found.
constexpr uint32_t MaxSamples{256};

// Of where a particle that is stopped goes back to, seen by who goes as most do, for each point of its path. More: the particles that
// may be stopped look around more times, each of the points of their path times this. Fewer: every particle looks further, when most
// go fast.
constexpr uint32_t MaxCommonSamples{8};

// A particle that goes less far than this in a step, in radii of the largest particle, is still: what runs into it finds it where it is,
// whether something stops it or not.
constexpr float StillTravelInRadii{0.25f};

}

void ContactFinder::Find(const ParticleArrays& particles, const std::span<const FixedParticleMove> fixedParticleMoves, const std::span<const ParticleRange> selfObjects,
                         const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, const float deltaSeconds) {
    _pairs.clear();
    _findParticlePairs(particles, fixedParticleMoves, planes, solids, settings, deltaSeconds);
    _findSelfPairs(particles, selfObjects, settings.Substeps);
}

#pragma region Getters

std::span<const ContactPair> ContactFinder::GetPairs() const {
    return _pairs;
}

std::span<const uint32_t> ContactFinder::GetCollidingParticles() const {
    return _collidingParticles;
}

std::size_t ContactFinder::GetSearchedParticleCount() const {
    return _searchedParticles.size();
}

#pragma endregion

void ContactFinder::_findParticlePairs(const ParticleArrays& particles, const std::span<const FixedParticleMove> fixedParticleMoves, const MovingPlanes& planes,
                                       const MovingSolids& solids, const ParticleSolverSettings& settings, const float deltaSeconds) {
    _step = {};
    _searchedParticles.clear();
    _collectMotions(particles, fixedParticleMoves, deltaSeconds);
    if (_collidingParticles.size() < 2) {
        return;
    }
    _step.Slack = glm::length(settings.Gravity) * deltaSeconds * deltaSeconds;

    // A cloth that is waved in the air has nothing to touch, and its particles do not collide with each other: looking for what is
    // near each of them, along its whole path, took all the time of the step (measured: from 8 to 50 ms, and to 3 seconds next to a
    // pile, for a cloth of 441 particles moved by 2 m in a step, in Debug). From here on, only the particles that are searched.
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

void ContactFinder::_collectMotions(const ParticleArrays& particles, const std::span<const FixedParticleMove> fixedParticleMoves, const float deltaSeconds) {
    _collidingParticles.clear();
    _stepMotions.clear();
    for (auto i{0uz}; i < particles.Positions.size(); ++i) {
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

    // The objects: the particles that were added together are next to each other, and have the group of their object. The ones that
    // collide with everything have none: those that are next to each other count as one object here.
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

    // Which objects are near which: sorted by where they begin along X, each is compared only with the ones that begin before it ends.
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

    // The particles that collide with everything are all searched: they have each other. The ones of an object, only where another
    // object is. Their motions are packed along with them.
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
    // A particle goes straight unless something stops it: a plane, or a particle that is nearly still, as the ones of a pile. A fast
    // one that may be stopped is then anywhere on its path for the rest of the step, and the ones behind it run into it.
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
    // What most of them do: the middle value of each coordinate. For who goes that way a pile at rest is at rest, and so is a block
    // that falls together, however fast it has become: only the particles that do something else go far, and only they cost more.
    // With the fastest speed of all instead, a single fast particle made every pair of the scene one to check (measured: 216 particles
    // in free fall, from 0 pairs to all the 23220 in 5 seconds, and from 1.4 to 18 ms for each step).
    // Most of the ones that collide with everything, when there are any: they are the ones that look for each other. Seen by a cloth
    // that is swept over a pile at rest, every particle of the pile would have a long path, among the paths of all the others.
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

    // The path of each particle in the step, seen by who goes as most do, is a segment. A slow one is a point of a SpatialHash, in
    // the middle of its path. A fast one is several points along it, close enough that none of what is next to the path is missed.
    // The particles of the objects are kept apart from the ones that collide with everything: next to a particle of a cloth there are
    // the other ones of the cloth, all along their paths, and it has nothing to do with them.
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

    // A particle that is stopped falls behind the others: seen by them, it goes back by what most do. Its points are also along that,
    // unless most are nearly still: it is then looked for a little further from the points of its path.
    const auto commonTravel{glm::length(_step.CommonMotion)};
    _step.CommonSampleCount = commonTravel > _step.StillTravel ? std::min(sampleCountFor(2.f * commonTravel), MaxCommonSamples) : 0u;
    const auto commonReach{_step.CommonSampleCount > 0 ? commonTravel / static_cast<float>(2 * _step.CommonSampleCount) : commonTravel};

    // Two particles that touch going straight are each within half a spacing of one of their points: those two points are this close,
    // at most, beyond the radius of the one that looks for the other. Further when one of the two may be stopped.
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

    // The pairs that touch going straight, each found once. With a single point for each particle, as in a pile at rest, none is found
    // twice from another one, and the points are in the order of the particles.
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
            // Most of the ones around a particle are too far for this motion to bring them together: the square of (touching + the
            // length of the motion) is at most twice the sum of the two squares. Then the test of _touchGoingStraight(), with what is
            // already here.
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
            // Among the ones that collide with everything: two of them are found from the one that comes first, and one of them
            // and a particle of an object from the latter, which is the only one of the two that looks there.
            _spatialHash.ForEachNear(_samplePositions[sample], firstRadius + straightReach, [&](const uint32_t otherSample) {
                const auto secondIndex{hasPaths ? _sampleOwners[otherSample] : otherSample};
                if (firstGroup != 0 || secondIndex > firstIndex) {
                    found(secondIndex);
                }
            });
            // Among the ones of the objects, only from an object that is near another one: from the particle that comes first.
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

    // The pairs that touch only if one of the two is stopped on its way: found from the ones that may be, which are more as they are
    // found. The same pair may be found from both. Only with the particles that are not still: a still one is where it was, wherever
    // the other stops, and if they touch they are already among the pairs.
    _stoppedPairs.clear();
    for (auto next{0uz}; next < _stoppables.size(); ++next) {
        const auto firstIndex{_stoppables[next]};
        // A particle of an object looks among the other objects only if one is near. And nobody looks where nothing else moves, as a
        // cloth that is swept over a pile at rest.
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
        // Where it is at each moment if it is stopped at an earlier one: on its path until then, going back by what most do after.
        const auto start{_positionOf(particles, firstIndex)};
        const auto motion{_stepMotions[firstIndex] - commonMotion};
        const auto sampleCount{_firstSamples[firstIndex + 1] - _firstSamples[firstIndex]};
        for (uint32_t sample{0}; sample < sampleCount; ++sample) {
            const auto along{(static_cast<float>(sample) + 0.5f) / static_cast<float>(sampleCount)};
            lookAround(start + motion * along);
            for (uint32_t commonSample{0}; commonSample < commonSampleCount; ++commonSample) {
                const auto back{(static_cast<float>(commonSample) + 0.5f) / static_cast<float>(commonSampleCount)};
                // Stopped at "along" of the step, there is no more than the rest of it to go back in.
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
        // The ones that may touch during the step are the ones that are near when it begins: each goes no further than
        // SelfTravelShare of how far they are kept in a substep. As Mueller does (see SelfTravelShare), who takes the pairs closer
        // than what a particle travels in a step; here that is added to how far they are kept, so that the pairs that touch are
        // found with any number of substeps.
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
                // Not the ones that are that close in the object at rest: next to each other on a thread, which holds them.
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
    // Seen from the second, the first goes along a segment: does it pass within touching of it? In coordinates around the second, not
    // of the world: far from the origin the difference of two near positions is exact, a position plus a motion is not.
    // The comparison is exact because touching has the slack in it (what the gravity adds in the step, millimeters): a pair that
    // rounding takes in or leaves out at the threshold is still that far from touching.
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
