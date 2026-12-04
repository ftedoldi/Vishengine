#include "ParticleSolver.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>

namespace {

// Two spheres in the same place must still be taken apart, along any direction: a plane that is put over a pile leaves the spheres of
// each of its columns at the same point. Up, which is where a floor leaves room.
constexpr glm::vec3 SamePlaceDirection{0.f, 1.f, 0.f};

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

// The closest that two points get, each anywhere on its segment: from its start, along its motion. Each point on its own, not at the
// same time: of two paths, not of two particles (that is TouchGoingStraight).
// Ericson, Real-Time Collision Detection, 5.1.9 (ClosestPtSegmentSegment). His tests against zero are exact here as in his parallel
// case: they only keep a division by zero out, and at zero both answers are good. A segment that rounding left almost a point and is
// taken as a segment gives its own closest point, one that is taken as a point is wrong by its length, which is almost nothing.
float SegmentDistance(const glm::vec3 startA, const glm::vec3 motionA, const glm::vec3 startB, const glm::vec3 motionB) {
    const auto between{startA - startB};
    const auto lengthSquaredA{glm::dot(motionA, motionA)};
    const auto lengthSquaredB{glm::dot(motionB, motionB)};
    const auto alongA{glm::dot(motionA, between)};
    const auto alongB{glm::dot(motionB, between)};
    // Where the closest points are, from 0 at the start of each segment to 1 at its end.
    auto partA{0.f};
    auto partB{0.f};
    if (lengthSquaredA == 0.f && lengthSquaredB == 0.f) {
        return glm::length(between);
    }
    if (lengthSquaredA == 0.f) {
        partB = std::clamp(alongB / lengthSquaredB, 0.f, 1.f);
    } else if (lengthSquaredB == 0.f) {
        partA = std::clamp(-alongA / lengthSquaredA, 0.f, 1.f);
    } else {
        // The closest points of the two lines, then of the segments: the one that is beyond an end goes back to it, and the other one
        // goes where it is closest to that end.
        const auto together{glm::dot(motionA, motionB)};
        const auto denominator{lengthSquaredA * lengthSquaredB - together * together};
        // Parallel: any point of the first will do, the second follows. So nearly parallel that rounding is all of the denominator, the
        // point of the first may be off, but along such lines the distance barely changes: the error is less than the length of the
        // first times the sine of their angle, which there is rounding too.
        if (denominator > 0.f) {
            partA = std::clamp((together * alongB - alongA * lengthSquaredB) / denominator, 0.f, 1.f);
        }
        partB = (together * partA + alongB) / lengthSquaredB;
        if (partB < 0.f) {
            partB = 0.f;
            partA = std::clamp(-alongA / lengthSquaredA, 0.f, 1.f);
        } else if (partB > 1.f) {
            partB = 1.f;
            partA = std::clamp((together - alongA) / lengthSquaredA, 0.f, 1.f);
        }
    }
    return glm::length(between + motionA * partA - motionB * partB);
}

// Do two points get within touching of each other during a step in which both go straight? difference is from the second to the first
// when it begins, motion is how far the first goes seen from the second.
bool TouchGoingStraight(const glm::vec3 difference, const glm::vec3 motion, const float touching) {
    const auto touchingSquared{touching * touching};
    const auto approach{-glm::dot(difference, motion)};
    // Going apart, or together: they are the closest when the step begins.
    if (approach <= 0.f) {
        return glm::dot(difference, difference) <= touchingSquared;
    }
    // Where they are the closest: on the way, or when the step ends.
    const auto closest{difference + std::min(approach / glm::dot(motion, motion), 1.f) * motion};
    return glm::dot(closest, closest) <= touchingSquared;
}

// Of what the two sides of a contact slid along each other in a substep, what the friction takes back: all of it, or as much as it
// can hold. slide: along the contact. hold: the friction times how far the contact pushes.
glm::vec3 SlideTakenBack(const glm::vec3 slide, const float hold) {
    const auto length{glm::length(slide)};
    return length > hold ? slide * (hold / length) : slide;
}

void Grow(Box& box, const Box& other) {
    box.Min = glm::min(box.Min, other.Min);
    box.Max = glm::max(box.Max, other.Max);
}

}

ParticleSolver::ParticleSolver(const ParticleSolverSettings settings) : _settings{settings} {}

uint32_t ParticleSolver::_allocateParticles(const uint32_t count) {
    if (const auto first{_particleRanges.Allocate(count)}) {
        return *first;
    }
    const auto capacity{_particleRanges.GrowToFit(count)};
    // The new places: still, fixed particles.
    _positions.resize(capacity, glm::vec3{0.f});
    _velocities.resize(capacity, glm::vec3{0.f});
    _corrections.resize(capacity, glm::vec3{0.f});
    _inverseMasses.resize(capacity, 0.f);
    _radii.resize(capacity, 0.f);
    _groups.resize(capacity, 0);
    _restPositions.resize(capacity, glm::vec3{0.f});
    _selfDistances.resize(capacity, 0.f);
    return *_particleRanges.Allocate(count);
}

ParticleRange ParticleSolver::AddParticles(const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses, const ParticleCollision collision) {
    assert(positions.size() == inverseMasses.size() && !positions.empty() && collision.Radius >= 0.f && collision.SelfDistance >= 0.f);
    assert(!(collision.WithEachOther && collision.SelfDistance > 0.f));
    const auto count{static_cast<uint32_t>(positions.size())};
    const ParticleRange range{.First = _allocateParticles(count), .Count = count};
    const auto group{collision.WithEachOther ? 0u : _nextGroup++};
    for (uint32_t i{0}; i < count; ++i) {
        assert(inverseMasses[i] >= 0.f);
        _positions[range.First + i] = positions[i];
        _velocities[range.First + i] = glm::vec3{0.f};
        _corrections[range.First + i] = glm::vec3{0.f};
        _inverseMasses[range.First + i] = inverseMasses[i];
        _radii[range.First + i] = collision.Radius;
        _groups[range.First + i] = group;
        _restPositions[range.First + i] = positions[i];
        _selfDistances[range.First + i] = collision.SelfDistance;
    }
    if (collision.SelfDistance > 0.f) {
        _selfObjects.push_back(range);
    }
    _constraints.ForgetParticles(range);
    return range;
}

void ParticleSolver::RemoveParticles(const ParticleRange particles) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _velocities[i] = glm::vec3{0.f};
        _inverseMasses[i] = 0.f;
        _radii[i] = 0.f;
        _groups[i] = 0;
        _selfDistances[i] = 0.f;
    }
    std::erase_if(_selfObjects, [&](const ParticleRange object) { return object.First == particles.First; });
    _constraints.ForgetParticles(particles);
    _particleRanges.Free(particles.First, particles.Count);
}

ConstraintRange ParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    return _constraints.Add(constraints, _inverseMasses);
}

void ParticleSolver::RemoveDistanceConstraints(const ConstraintRange constraints) {
    _constraints.Remove(constraints);
}

uint32_t ParticleSolver::AddParticle(const glm::vec3 position, const float mass, const float radius) {
    assert(mass > 0.f);
    const auto inverseMass{1.f / mass};
    return AddParticles({&position, 1}, {&inverseMass, 1}, {.Radius = radius, .WithEachOther = true}).First;
}

uint32_t ParticleSolver::AddFixedParticle(const glm::vec3 position, const float radius) {
    constexpr float inverseMass{0.f};
    return AddParticles({&position, 1}, {&inverseMass, 1}, {.Radius = radius, .WithEachOther = true}).First;
}

void ParticleSolver::SetPlanes(const std::span<const Plane> planes) {
    _planes.Set(planes);
}

void ParticleSolver::MovePlane(const uint32_t plane, const Plane& target) {
    _planes.Move(plane, target);
}

void ParticleSolver::SetSolids(const std::span<const Solid> solids) {
    _solids.Set(solids);
}

void ParticleSolver::MoveSolid(const uint32_t solid, const Solid& target) {
    _solids.Move(solid, target);
}

uint32_t ParticleSolver::AddDistanceConstraint(const DistanceConstraint constraint) {
    return AddDistanceConstraints({&constraint, 1}).First;
}

uint32_t ParticleSolver::AddDistanceConstraint(const uint32_t first, const uint32_t second, const float compliance) {
    return AddDistanceConstraint({.First = first, .Second = second, .RestLength = GetDistance(first, second), .Compliance = compliance});
}

void ParticleSolver::Step(const float deltaSeconds) {
    if (!(deltaSeconds > 0.f) || _settings.Substeps == 0) {
        return;
    }
    _constraints.Sort();
    _findContactPairs(deltaSeconds);
    _findSelfPairs();
    _planes.BeginStep(deltaSeconds);
    _solids.BeginStep(deltaSeconds);

    const auto substepSeconds{deltaSeconds / static_cast<float>(_settings.Substeps)};
    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        for (const auto& [particle, start, target] : _fixedParticleMoves) {
            _positions[particle] = glm::mix(start, target, progress);
        }
        _planes.Advance(progress);
        _solids.Advance(progress);
        _integrate(substepSeconds);
        _solveDistanceConstraints(substepSeconds);
        _solveContacts(substepSeconds);
        _updateVelocities(substepSeconds);
        _solveContactVelocities(substepSeconds);
    }
    _fixedParticleMoves.clear();
    _planes.EndStep();
    _solids.EndStep();
}

void ParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    // A fixed particle stays still.
    if (_inverseMasses[particle] > 0.f) {
        _velocities[particle] = velocity;
    }
}

void ParticleSolver::CarryParticles(const ParticleRange particles, const glm::vec3 pivot, const glm::quat rotation, const glm::vec3 translation) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _positions[i] = pivot + rotation * (_positions[i] - pivot) + translation;
        _velocities[i] = rotation * _velocities[i];
    }
}

void ParticleSolver::MoveFixedParticle(const uint32_t particle, const glm::vec3 position) {
    assert(_inverseMasses[particle] == 0.f);
    _fixedParticleMoves.push_back({.Particle = particle, .Start = _positions[particle], .Target = position});
}

void ParticleSolver::SetPosition(const uint32_t particle, const glm::vec3 position) {
    _positions[particle] = position;
}

void ParticleSolver::Translate(const glm::vec3 offset) {
    for (auto& position : _positions) {
        position += offset;
    }
    _planes.Translate(offset);
    _solids.Translate(offset);
}

float ParticleSolver::GetDistance(const uint32_t first, const uint32_t second) const {
    return glm::distance(_positions[first], _positions[second]);
}

void ParticleSolver::_integrate(const float substepSeconds) {
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _corrections[i] = glm::vec3{0.f};
        if (_inverseMasses[i] > 0.f) {
            _velocities[i] += _settings.Gravity * substepSeconds;
            // No further than a part of how thick its object is: see SelfTravelShare.
            if (const auto selfDistance{_selfDistances[i]}; selfDistance > 0.f) {
                const auto limit{SelfTravelShare * selfDistance / substepSeconds};
                if (const auto speed{glm::length(_velocities[i])}; speed > limit) {
                    _velocities[i] *= limit / speed;
                }
            }
            _positions[i] += _velocities[i] * substepSeconds;
        }
    }
}

void ParticleSolver::_solveDistanceConstraints(const float substepSeconds) {
    // The compliance in units of the substep: the shorter the substep, the stiffer a soft constraint must push to stay as soft.
    const auto substepSquared{substepSeconds * substepSeconds};
    // One after the other (Gauss-Seidel), color after color: a constraint sees the corrections of the ones of the colors before its
    // own, and the ones of its color move other particles.
    for (const auto& [first, second, restLength, compliance] : _constraints.GetSorted()) {
        // More than 0: the constraints between two fixed particles have no color, and are not here.
        const auto weightSum{_inverseMasses[first] + _inverseMasses[second]};
        const auto difference{_positions[first] - _positions[second]};
        const auto length{glm::length(difference)};
        // In the same place there is no direction to push them along.
        if (length < SamePlaceDistance) {
            continue;
        }
        // C: how far the constraint is from being satisfied. Its gradient for the first particle is the direction from the second one to
        // it, and the opposite for the second.
        const auto error{length - restLength};
        const auto direction{difference / length};
        // Delta lambda: how hard to push (times the substep squared). A single correction for each substep, so lambda starts from 0.
        _push(first, second, direction, -error / (weightSum + compliance / substepSquared));
    }
}

void ParticleSolver::_chooseSearchedParticles(const float slack) {
    // Where a particle may be during the step, and touch another one.
    const auto sweptBoxOf{[&](const uint32_t index) {
        const auto particle{_collidingParticles[index]};
        const auto start{_positions[particle]};
        const auto end{start + _stepMotions[index]};
        const glm::vec3 margin{_radii[particle] + slack};
        return Box{glm::min(start, end) - margin, glm::max(start, end) + margin};
    }};

    // The objects: the particles that were added together are next to each other, and have the group of their object. The ones that
    // collide with everything have none: those that are next to each other count as one object here.
    _sweptObjects.clear();
    auto hasGrouped{false};
    for (uint32_t index{0}; index < _collidingParticles.size(); ++index) {
        const auto group{_groups[_collidingParticles[index]]};
        if (index == 0 || group != _groups[_collidingParticles[index - 1]]) {
            _sweptObjects.push_back({.Bounds = Box::Empty(), .Partners = Box::Empty(), .First = index, .Count = 0, .IsGrouped = group != 0});
            hasGrouped = hasGrouped || group != 0;
        }
        ++_sweptObjects.back().Count;
        Grow(_sweptObjects.back().Bounds, sweptBoxOf(index));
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
            Grow(object.Partners, other.Bounds);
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

void ParticleSolver::_findContactPairs(const float deltaSeconds) {
    _contactPairs.clear();
    _collidingParticles.clear();
    _searchedParticles.clear();
    _stepMotions.clear();
    auto maxRadius{0.f};
    for (auto i{0uz}; i < _positions.size(); ++i) {
        if (_radii[i] > 0.f) {
            _collidingParticles.push_back(static_cast<uint32_t>(i));
            _stepMotions.push_back(_velocities[i] * deltaSeconds);
            maxRadius = std::max(maxRadius, _radii[i]);
        }
    }
    if (_collidingParticles.size() < 2) {
        return;
    }
    // A fixed particle that is moved goes where it is put. (The colliding particles are in the order of their indices.)
    for (const auto& [particle, start, target] : _fixedParticleMoves) {
        if (_radii[particle] > 0.f) {
            const auto index{std::ranges::lower_bound(_collidingParticles, particle) - _collidingParticles.begin()};
            _stepMotions[index] = target - start;
        }
    }

    // What the velocity of a particle does not say about how far it goes: what the gravity adds during the step.
    const auto slack{glm::length(_settings.Gravity) * deltaSeconds * deltaSeconds};

    // A cloth that is waved in the air has nothing to touch, and its particles do not collide with each other: looking for what is
    // near each of them, along its whole path, took all the time of the step (measured: from 8 to 50 ms, and to 3 seconds next to a
    // pile, for a cloth of 441 particles moved by 2 m in a step, in Debug). From here on, only the particles that are searched.
    _chooseSearchedParticles(slack);
    const auto count{static_cast<uint32_t>(_searchedParticles.size())};
    if (count < 2) {
        return;
    }
    const auto positionOf{[&](const uint32_t index) { return _positions[_searchedParticles[index]]; }};
    const auto isGrouped{[&](const uint32_t index) { return _groups[_searchedParticles[index]] != 0; }};

    // A particle goes straight unless something stops it: a plane, or a particle that is nearly still, as the ones of a pile. A fast
    // one that may be stopped is then anywhere on its path for the rest of the step, and the ones behind it run into it.
    const auto stillTravel{StillTravelInRadii * maxRadius};
    _motionKinds.resize(count);
    _stoppables.clear();
    // How many are not still, among the particles that collide with everything and among the ones of the objects.
    uint32_t movingLooseCount{0};
    uint32_t movingGroupedCount{0};
    for (uint32_t index{0}; index < count; ++index) {
        const auto& motion{_stepMotions[index]};
        _motionKinds[index] = glm::dot(motion, motion) > stillTravel * stillTravel ? MotionKind::Fast : MotionKind::Still;
        if (_motionKinds[index] == MotionKind::Still) {
            continue;
        }
        ++(isGrouped(index) ? movingGroupedCount : movingLooseCount);
        if (_inverseMasses[_searchedParticles[index]] == 0.f) {
            continue;
        }
        // Does its path reach a plane, where the plane is now or where it will be?
        const auto reachesAPlane{[&](const Plane& plane) {
            const auto start{glm::dot(plane.Normal, positionOf(index))};
            return std::min(start, start + glm::dot(plane.Normal, motion)) + plane.Distance < _radii[_searchedParticles[index]] + slack;
        }};
        // Or a solid, anywhere on its own way?
        const auto reachesASolid{[&] {
            const auto solids{_solids.Get()};
            const auto targets{_solids.GetTargets()};
            for (auto solid{0uz}; solid < solids.size(); ++solid) {
                const auto closest{SegmentDistance(positionOf(index), motion, solids[solid].Position, targets[solid].Position - solids[solid].Position)};
                if (closest < FindReach(solids[solid]) + _radii[_searchedParticles[index]] + slack) {
                    return true;
                }
            }
            return false;
        }};
        if (std::ranges::any_of(_planes.Get(), reachesAPlane) || std::ranges::any_of(_planes.GetTargets(), reachesAPlane) || reachesASolid()) {
            _motionKinds[index] = MotionKind::Stoppable;
            _stoppables.push_back(index);
        }
    }

    // What most of them do: the middle value of each coordinate. For who goes that way a pile at rest is at rest, and so is a block
    // that falls together, however fast it has become: only the particles that do something else go far, and only they cost more.
    // With the fastest speed of all instead, a single fast particle made every pair of the scene one to check (measured: 216 particles
    // in free fall, from 0 pairs to all the 23220 in 5 seconds, and from 1.4 to 18 ms for each step).
    // Most of the ones that collide with everything, when there are any: they are the ones that look for each other. Seen by a cloth
    // that is swept over a pile at rest, every particle of the pile would have a long path, among the paths of all the others.
    _sortedMotions.clear();
    for (uint32_t index{0}; index < count; ++index) {
        if (!isGrouped(index)) {
            _sortedMotions.push_back(_stepMotions[index]);
        }
    }
    if (_sortedMotions.empty()) {
        _sortedMotions = _stepMotions;
    }
    const auto middle{_sortedMotions.begin() + static_cast<std::ptrdiff_t>(_sortedMotions.size() / 2)};
    glm::vec3 commonMotion{};
    for (glm::length_t axis{0}; axis < 3; ++axis) {
        std::ranges::nth_element(_sortedMotions, middle, {}, [axis](const glm::vec3 motion) { return motion[axis]; });
        commonMotion[axis] = (*middle)[axis];
    }

    // How many points along a path of this length, and how far from the nearest of them a point of the path can be.
    const auto spacing{SampleSpacingInRadii * maxRadius};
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
        const auto motion{_stepMotions[index] - commonMotion};
        const auto travel{glm::length(motion)};
        const auto sampleCount{sampleCountFor(travel)};
        maxHalfSpacing = std::max(maxHalfSpacing, travel / static_cast<float>(2 * sampleCount));
        auto& samples{isGrouped(index) ? _groupedSamples : _looseSamples};
        for (uint32_t sample{0}; sample < sampleCount; ++sample) {
            samples.push_back(static_cast<uint32_t>(_samplePositions.size()));
            _samplePositions.push_back(positionOf(index) + motion * ((static_cast<float>(sample) + 0.5f) / static_cast<float>(sampleCount)));
            _sampleOwners.push_back(index);
        }
    }
    _firstSamples[count] = static_cast<uint32_t>(_samplePositions.size());

    // A particle that is stopped falls behind the others: seen by them, it goes back by what most do. Its points are also along that,
    // unless most are nearly still: it is then looked for a little further from the points of its path.
    const auto commonTravel{glm::length(commonMotion)};
    const auto commonSampleCount{commonTravel > stillTravel ? std::min(sampleCountFor(2.f * commonTravel), MaxCommonSamples) : 0u};
    const auto commonReach{commonSampleCount > 0 ? commonTravel / static_cast<float>(2 * commonSampleCount) : commonTravel};

    // Two particles that touch going straight are each within half a spacing of one of their points: those two points are this close,
    // at most, beyond the radius of the one that looks for the other. Further when one of the two may be stopped.
    const auto straightReach{maxRadius + 2.f * maxHalfSpacing + 2.f * slack};
    const auto reach{straightReach + commonReach};
    _spatialHash.Build(_samplePositions, _looseSamples, maxRadius + reach);
    _groupedHash.Build(_samplePositions, _groupedSamples, maxRadius + reach);

    _lastFinders.assign(count, 0);
    uint32_t pass{0};
    // Not two particles of the same group, nor two that do not move.
    const auto canCollide{[&](const uint32_t firstIndex, const uint32_t secondIndex) {
        const auto first{_searchedParticles[firstIndex]};
        const auto second{_searchedParticles[secondIndex]};
        return !(_groups[first] != 0 && _groups[first] == _groups[second]) && _inverseMasses[first] + _inverseMasses[second] != 0.f;
    }};
    const auto touchingDistance{[&](const uint32_t firstIndex, const uint32_t secondIndex) {
        return _radii[_searchedParticles[firstIndex]] + _radii[_searchedParticles[secondIndex]] + 2.f * slack;
    }};
    // Do the two touch during the step, each going straight? What one does seen from the other is a segment too.
    const auto touchGoingStraight{[&](const uint32_t firstIndex, const uint32_t secondIndex) {
        return TouchGoingStraight(positionOf(firstIndex) - positionOf(secondIndex), _stepMotions[firstIndex] - _stepMotions[secondIndex],
                                  touchingDistance(firstIndex, secondIndex));
    }};
    const auto makeStoppable{[&](const uint32_t index) {
        if (_motionKinds[index] == MotionKind::Fast && _inverseMasses[_searchedParticles[index]] > 0.f) {
            _motionKinds[index] = MotionKind::Stoppable;
            _stoppables.push_back(index);
        }
    }};

    // The pairs that touch going straight, each found once. With a single point for each particle, as in a pile at rest, none is found
    // twice from another one, and the points are in the order of the particles.
    const auto hasPaths{_samplePositions.size() > count};
    for (uint32_t firstIndex{0}; firstIndex < count; ++firstIndex) {
        ++pass;
        const auto firstPosition{positionOf(firstIndex)};
        const auto firstMotion{_stepMotions[firstIndex]};
        const auto firstRadius{_radii[_searchedParticles[firstIndex]]};
        const auto firstGroup{_groups[_searchedParticles[firstIndex]]};
        const auto found{[&](const uint32_t secondIndex) {
            if (hasPaths) {
                if (_lastFinders[secondIndex] == pass) {
                    return;
                }
                _lastFinders[secondIndex] = pass;
            }
            const auto touching{firstRadius + _radii[_searchedParticles[secondIndex]] + 2.f * slack};
            const auto difference{firstPosition - positionOf(secondIndex)};
            const auto motion{firstMotion - _stepMotions[secondIndex]};
            // Most of the ones around a particle are too far for this motion to bring them together: the square of (touching + the
            // length of the motion) is at most twice the sum of the two squares.
            if (glm::dot(difference, difference) > 2.f * (touching * touching + glm::dot(motion, motion)) ||
                !TouchGoingStraight(difference, motion, touching) || !canCollide(firstIndex, secondIndex)) {
                return;
            }
            _contactPairs.push_back({.First = _searchedParticles[firstIndex], .Second = _searchedParticles[secondIndex]});
            if (_motionKinds[secondIndex] == MotionKind::Still) {
                makeStoppable(firstIndex);
            }
            if (_motionKinds[firstIndex] == MotionKind::Still) {
                makeStoppable(secondIndex);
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
                    if (secondIndex > firstIndex && _groups[_searchedParticles[secondIndex]] != firstGroup) {
                        found(secondIndex);
                    }
                });
            }
        }
    }

    // The pairs that touch only if one of the two is stopped on its way: found from the ones that may be, which are more as they are
    // found. The same pair may be found from both. Only with the particles that are not still: a still one is where it was, wherever
    // the other stops, and if they touch they are already among the pairs.
    _stoppedPairs.clear();
    for (auto next{0uz}; next < _stoppables.size(); ++next) {
        const auto firstIndex{_stoppables[next]};
        // A particle of an object looks among the other objects only if one is near. And nobody looks where nothing else moves, as a
        // cloth that is swept over a pile at rest.
        const auto searchesLoose{movingLooseCount > (isGrouped(firstIndex) ? 0u : 1u)};
        const auto searchesGrouped{(!isGrouped(firstIndex) || _searchesGrouped[firstIndex] != 0) && movingGroupedCount > (isGrouped(firstIndex) ? 1u : 0u)};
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
            if (!canCollide(firstIndex, secondIndex)) {
                return;
            }
            const auto closest{SegmentDistance(positionOf(firstIndex), _stepMotions[firstIndex], positionOf(secondIndex), _stepMotions[secondIndex])};
            if (closest > touchingDistance(firstIndex, secondIndex)) {
                return;
            }
            // The other ones are already among the pairs.
            if (!touchGoingStraight(firstIndex, secondIndex)) {
                const auto [first, second]{std::minmax(_searchedParticles[firstIndex], _searchedParticles[secondIndex])};
                _stoppedPairs.push_back({.First = first, .Second = second});
            }
            // What runs into a particle that may be stopped may be stopped by it.
            makeStoppable(secondIndex);
        }};
        const auto distance{_radii[_searchedParticles[firstIndex]] + reach};
        const auto lookAround{[&](const glm::vec3 position) {
            if (searchesLoose) {
                _spatialHash.ForEachNear(position, distance, visit);
            }
            if (searchesGrouped) {
                _groupedHash.ForEachNear(position, distance, visit);
            }
        }};
        // Where it is at each moment if it is stopped at an earlier one: on its path until then, going back by what most do after.
        const auto motion{_stepMotions[firstIndex] - commonMotion};
        const auto sampleCount{_firstSamples[firstIndex + 1] - _firstSamples[firstIndex]};
        for (uint32_t sample{0}; sample < sampleCount; ++sample) {
            const auto along{(static_cast<float>(sample) + 0.5f) / static_cast<float>(sampleCount)};
            lookAround(positionOf(firstIndex) + motion * along);
            for (uint32_t commonSample{0}; commonSample < commonSampleCount; ++commonSample) {
                const auto back{(static_cast<float>(commonSample) + 0.5f) / static_cast<float>(commonSampleCount)};
                // Stopped at "along" of the step, there is no more than the rest of it to go back in.
                if (along + back <= 1.f + 0.5f / static_cast<float>(sampleCount) + 0.5f / static_cast<float>(commonSampleCount)) {
                    lookAround(positionOf(firstIndex) + motion * along - commonMotion * back);
                }
            }
        }
    }
    const auto byParticles{[](const ContactPair& pair) { return std::pair{pair.First, pair.Second}; }};
    std::ranges::sort(_stoppedPairs, {}, byParticles);
    const auto repeated{std::ranges::unique(_stoppedPairs, {}, byParticles)};
    _contactPairs.insert(_contactPairs.end(), _stoppedPairs.begin(), repeated.begin());
}

void ParticleSolver::_findSelfPairs() {
    for (const auto [first, count] : _selfObjects) {
        _selfParticles.resize(count);
        std::ranges::iota(_selfParticles, first);
        // The ones that may touch during the step are the ones that are near when it begins: each goes no further than
        // SelfTravelShare of how far they are kept in a substep. As Mueller does (see SelfTravelShare), who takes the pairs closer
        // than what a particle travels in a step; here that is added to how far they are kept, so that the pairs that touch are
        // found with any number of substeps.
        const auto selfDistance{_selfDistances[first]};
        const auto reach{selfDistance * (1.f + SelfTravelShare * static_cast<float>(_settings.Substeps))};
        _selfHash.Build(_positions, _selfParticles, reach);
        for (uint32_t i{0}; i < count; ++i) {
            const auto particle{first + i};
            _selfHash.ForEachNear(_positions[particle], reach, [&](const uint32_t other) {
                // Each pair once, and not two that nothing moves.
                if (other <= particle || _inverseMasses[particle] + _inverseMasses[other] == 0.f) {
                    return;
                }
                // Not the ones that are that close in the object at rest: next to each other on a thread, which holds them.
                if (glm::distance(_restPositions[particle], _restPositions[other]) > selfDistance * NextToEachOther &&
                    glm::distance(_positions[particle], _positions[other]) <= reach) {
                    _contactPairs.push_back({.First = particle, .Second = other, .Distance = selfDistance});
                }
            });
        }
    }
}

void ParticleSolver::_solveContacts(const float substepSeconds) {
    _touchingContacts.clear();
    // How far a particle went in this substep by its motion: its velocity, and what the constraints added to it. Not what took it out
    // of an overlap, which is not counted in _corrections.
    const auto motionOf{[&](const uint32_t particle) { return _velocities[particle] * substepSeconds + _corrections[particle]; }};
    // And what leaving an overlap may add to it.
    const auto allowance{LeavingSubsteps * glm::length(_settings.Gravity) * substepSeconds * substepSeconds};

    // Particle against particle: a distance constraint that only pushes, when they are closer than their radii. The velocities are still
    // the ones of the free motion: what they were doing before the contact.
    for (const auto [first, second, distance] : _contactPairs) {
        const auto difference{_positions[first] - _positions[second]};
        const auto length{glm::length(difference)};
        const auto minimum{distance > 0.f ? distance : _radii[first] + _radii[second]};
        if (length >= minimum) {
            continue;
        }
        const auto normal{length < SamePlaceDistance ? SamePlaceDirection : difference / length};
        _touchingContacts.push_back({.First = first, .Second = second, .Normal = normal,
                                     .NormalSpeedBefore = glm::dot(normal, _velocities[first] - _velocities[second])});
        const auto depth{minimum - length};
        const auto push{depth / (_inverseMasses[first] + _inverseMasses[second]) * normal};
        _positions[first] += _inverseMasses[first] * push;
        _positions[second] -= _inverseMasses[second] * push;
        // The part of the overlap that they made in this substep, by coming closer, is stopped: a motion. The rest was already there.
        const auto stopped{std::clamp((allowance - glm::dot(normal, motionOf(first) - motionOf(second))) / depth, 0.f, 1.f)};
        _corrections[first] += stopped * _inverseMasses[first] * push;
        _corrections[second] -= stopped * _inverseMasses[second] * push;

        // What the two slid along each other in this substep is taken back, shared as the push is: a motion too.
        const auto slide{motionOf(first) - motionOf(second)};
        const auto back{SlideTakenBack(slide - glm::dot(slide, normal) * normal, _settings.Friction * depth) / (_inverseMasses[first] + _inverseMasses[second])};
        _positions[first] -= _inverseMasses[first] * back;
        _positions[second] += _inverseMasses[second] * back;
        _corrections[first] -= _inverseMasses[first] * back;
        _corrections[second] += _inverseMasses[second] * back;
    }

    // Particle against what does not give way, a plane or a solid: the particle takes all the correction.
    // separation: how far out of it the particle is, which is less than 0. surfaceSpeed: how fast its surface goes along normal where
    // the particle is. surfaceVelocity: how its surface moves along itself there.
    const auto pushOut{[&](const uint32_t particle, const glm::vec3 normal, const float separation, const float surfaceSpeed, const glm::vec3 surfaceVelocity) {
        _touchingContacts.push_back({.First = particle, .Second = StaticSide, .Normal = normal,
                                     .NormalSpeedBefore = glm::dot(normal, _velocities[particle]) - surfaceSpeed, .StaticSpeed = surfaceSpeed});
        const auto stopped{std::clamp((allowance + surfaceSpeed * substepSeconds - glm::dot(normal, motionOf(particle))) / -separation, 0.f, 1.f)};
        // Out of the part of the overlap that was already there, all the way: but a particle of an object that is kept out of
        // itself by no more than it may travel in a substep (see SelfTravelShare). As the largest speed at which an overlap is
        // left in Macklin et al., "Small Steps in Physics Simulation", 2019, eq. 10.
        const auto selfDistance{_selfDistances[particle]};
        const auto alreadyThere{-separation * (1.f - stopped)};
        const auto left{selfDistance > 0.f ? std::min(alreadyThere, SelfTravelShare * selfDistance) : alreadyThere};
        _positions[particle] += (-separation * stopped + left) * normal;
        _corrections[particle] -= stopped * separation * normal;

        // What it slid along the surface in this substep is taken back.
        const auto slide{motionOf(particle) - surfaceVelocity * substepSeconds};
        const auto back{SlideTakenBack(slide - glm::dot(slide, normal) * normal, _settings.Friction * -separation)};
        _positions[particle] -= back;
        _corrections[particle] -= back;
    }};
    const auto planes{_planes.Get()};
    const auto planeSpeeds{_planes.GetSpeeds()};
    const auto solids{_solids.Get()};
    const auto solidMotions{_solids.GetMotions()};
    for (const auto particle : _collidingParticles) {
        if (_inverseMasses[particle] == 0.f) {
            continue;
        }
        for (auto plane{0uz}; plane < planes.size(); ++plane) {
            const auto& [normal, distance]{planes[plane]};
            const auto separation{glm::dot(normal, _positions[particle]) + distance - _radii[particle]};
            if (separation < 0.f) {
                // A plane that moves: how fast its surface comes, where the particle is. Along itself, a plane does not move.
                pushOut(particle, normal, separation, glm::dot(planeSpeeds[plane].Gradient, _positions[particle]) + planeSpeeds[plane].Offset, glm::vec3{0.f});
            }
        }
        for (auto solid{0uz}; solid < solids.size(); ++solid) {
            // A solid that moves and turns: how its surface goes where the particle is.
            const auto surfaceVelocity{solidMotions[solid].Velocity + glm::cross(solidMotions[solid].AngularVelocity, _positions[particle] - solids[solid].Position)};
            // How the particle moved in this substep, as the solid saw it: what tells the sides of a mesh.
            const auto [normal, distance]{FindSurface(solids[solid], _positions[particle], motionOf(particle) - surfaceVelocity * substepSeconds, _radii[particle])};
            if (const auto separation{distance - _radii[particle]}; separation < 0.f) {
                pushOut(particle, normal, separation, glm::dot(normal, surfaceVelocity), surfaceVelocity);
            }
        }
    }
}

void ParticleSolver::_solveContactVelocities(const float substepSeconds) {
    // Slower impacts do not bounce: what the gravity adds in a couple of substeps. Otherwise a particle at rest on the floor, which the
    // gravity pushes into it at every substep, would bounce up by a little every time.
    const auto restingSpeed{RestingSubsteps * glm::length(_settings.Gravity) * substepSeconds};
    for (const auto& [first, second, normal, normalSpeedBefore, staticSpeed] : _touchingContacts) {
        const auto isStatic{second == StaticSide};
        const auto weightFirst{_inverseMasses[first]};
        const auto weightSecond{isStatic ? 0.f : _inverseMasses[second]};
        // Of the first seen from the second: from the surface of the plane, when it moves.
        const auto normalSpeed{glm::dot(normal, _velocities[first] - (isStatic ? glm::vec3{0.f} : _velocities[second])) - staticSpeed};
        // Coming closer: they bounce back by the restitution. Already going apart: they go on as they were, the push does not add to it.
        const auto isImpact{normalSpeedBefore < -restingSpeed};
        const auto wantedSpeed{isImpact ? -_settings.Restitution * normalSpeedBefore : std::max(normalSpeedBefore, 0.f)};
        // Shared as the corrections are, by the inverse masses: the momentum does not change.
        const auto change{(wantedSpeed - normalSpeed) / (weightFirst + weightSecond) * normal};
        _velocities[first] += weightFirst * change;
        if (!isStatic) {
            _velocities[second] -= weightSecond * change;
        }
    }
}

void ParticleSolver::_push(const uint32_t first, const uint32_t second, const glm::vec3 direction, const float deltaLambda) {
    const auto correctionFirst{_inverseMasses[first] * deltaLambda * direction};
    const auto correctionSecond{-_inverseMasses[second] * deltaLambda * direction};
    _positions[first] += correctionFirst;
    _positions[second] += correctionSecond;
    _corrections[first] += correctionFirst;
    _corrections[second] += correctionSecond;
}

void ParticleSolver::_updateVelocities(const float substepSeconds) {
    const auto inverseSubstep{1.f / substepSeconds};
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _velocities[i] += _corrections[i] * inverseSubstep;
    }
}
