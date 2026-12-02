#include "ParticleSolver.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>

namespace {

// A free place for a constraint: between a particle and itself, it has no direction to push along, and does nothing.
constexpr DistanceConstraint FreeConstraint{};

// Two particles closer than this are in the same place: there is no direction to push them apart along. Far below any rest length,
// above the lengths whose direction is only rounding.
constexpr float SamePlaceDistance{1e-9f};

// Grows a capacity so that count more fit at its end, at least doubling it: a few large growths rather than many small ones.
uint32_t GrowFor(RangeAllocator& ranges, const uint32_t count) {
    const auto capacity{std::max(ranges.GetCapacity() * 2, ranges.GetCapacity() + count)};
    ranges.Grow(capacity);
    return capacity;
}

}

ParticleSolver::ParticleSolver(const ParticleSolverSettings settings) : _settings{settings} {}

uint32_t ParticleSolver::_allocateParticles(const uint32_t count) {
    if (const auto first{_particleRanges.Allocate(count)}) {
        return *first;
    }
    const auto capacity{GrowFor(_particleRanges, count)};
    // The new places: still, fixed particles.
    _positions.resize(capacity, glm::vec3{0.f});
    _velocities.resize(capacity, glm::vec3{0.f});
    _corrections.resize(capacity, glm::vec3{0.f});
    _inverseMasses.resize(capacity, 0.f);
    _radii.resize(capacity, 0.f);
    _groups.resize(capacity, 0);
    return *_particleRanges.Allocate(count);
}

uint32_t ParticleSolver::_allocateConstraints(const uint32_t count) {
    if (const auto first{_constraintRanges.Allocate(count)}) {
        return *first;
    }
    _distanceConstraints.resize(GrowFor(_constraintRanges, count), FreeConstraint);
    return *_constraintRanges.Allocate(count);
}

ParticleRange ParticleSolver::AddParticles(const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses, const ParticleCollision collision) {
    assert(positions.size() == inverseMasses.size() && !positions.empty() && collision.Radius >= 0.f);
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
    }
    return range;
}

void ParticleSolver::RemoveParticles(const ParticleRange particles) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _velocities[i] = glm::vec3{0.f};
        _inverseMasses[i] = 0.f;
        _radii[i] = 0.f;
        _groups[i] = 0;
    }
    _particleRanges.Free(particles.First, particles.Count);
}

ConstraintRange ParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    if (constraints.empty()) {
        return {};
    }
    const auto count{static_cast<uint32_t>(constraints.size())};
    const ConstraintRange range{.First = _allocateConstraints(count), .Count = count};
    for (uint32_t i{0}; i < count; ++i) {
        const auto& constraint{constraints[i]};
        assert(constraint.First < _positions.size() && constraint.Second < _positions.size());
        assert(constraint.RestLength >= 0.f && constraint.Compliance >= 0.f);
        _distanceConstraints[range.First + i] = constraint;
    }
    return range;
}

void ParticleSolver::RemoveDistanceConstraints(const ConstraintRange constraints) {
    if (constraints.Count == 0) {
        return;
    }
    std::fill_n(_distanceConstraints.begin() + constraints.First, constraints.Count, FreeConstraint);
    _constraintRanges.Free(constraints.First, constraints.Count);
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
    _planes.assign(planes.begin(), planes.end());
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
    _findContactPairs(deltaSeconds);
    const auto substepSeconds{deltaSeconds / static_cast<float>(_settings.Substeps)};
    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        for (const auto& [particle, start, target] : _fixedParticleMoves) {
            _positions[particle] = glm::mix(start, target, progress);
        }
        _integrate(substepSeconds);
        _solveDistanceConstraints(substepSeconds);
        _solveContacts();
        _updateVelocities(substepSeconds);
        _solveContactVelocities(substepSeconds);
    }
    _fixedParticleMoves.clear();
}

void ParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    // A fixed particle stays still.
    if (_inverseMasses[particle] > 0.f) {
        _velocities[particle] = velocity;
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
}

float ParticleSolver::GetDistance(const uint32_t first, const uint32_t second) const {
    return glm::distance(_positions[first], _positions[second]);
}

void ParticleSolver::_integrate(const float substepSeconds) {
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _corrections[i] = glm::vec3{0.f};
        if (_inverseMasses[i] > 0.f) {
            _velocities[i] += _settings.Gravity * substepSeconds;
            _positions[i] += _velocities[i] * substepSeconds;
        }
    }
}

void ParticleSolver::_solveDistanceConstraints(const float substepSeconds) {
    // The compliance in units of the substep: the shorter the substep, the stiffer a soft constraint must push to stay as soft.
    const auto substepSquared{substepSeconds * substepSeconds};
    // One after the other (Gauss-Seidel): a constraint sees the corrections of the previous ones.
    for (const auto& [first, second, restLength, compliance] : _distanceConstraints) {
        const auto weightFirst{_inverseMasses[first]};
        const auto weightSecond{_inverseMasses[second]};
        const auto weightSum{weightFirst + weightSecond};
        const auto difference{_positions[first] - _positions[second]};
        const auto length{glm::length(difference)};
        // Two fixed particles (their inverse masses are assigned zeros, so the sum is exact), two in the same place, or a free place.
        if (weightSum == 0.f || length < SamePlaceDistance) {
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

void ParticleSolver::_findContactPairs(const float deltaSeconds) {
    _contactPairs.clear();
    _collidingParticles.clear();
    auto maxRadius{0.f};
    auto maxSpeed{0.f};
    for (auto i{0uz}; i < _positions.size(); ++i) {
        if (_radii[i] > 0.f) {
            _collidingParticles.push_back(static_cast<uint32_t>(i));
            maxRadius = std::max(maxRadius, _radii[i]);
            maxSpeed = std::max(maxSpeed, glm::length(_velocities[i]));
        }
    }
    for (const auto& [_, start, target] : _fixedParticleMoves) {
        maxSpeed = std::max(maxSpeed, glm::distance(start, target) / deltaSeconds);
    }
    if (_collidingParticles.size() < 2) {
        return;
    }

    // How far a particle can go during the step: with its speed, and what the gravity adds to it. Two particles can come closer by twice as
    // much, so the pairs closer than the sum of their radii and this are the ones that may touch.
    const auto travel{(maxSpeed + glm::length(_settings.Gravity) * deltaSeconds) * deltaSeconds};
    const auto margin{2.f * travel};
    _spatialHash.Build(_positions, _collidingParticles, 2.f * maxRadius + margin);
    for (const auto first : _collidingParticles) {
        _spatialHash.ForEachNear(_positions[first], _radii[first] + maxRadius + margin, [&](const uint32_t second) {
            // Each pair once; not two particles of the same group, nor two that do not move.
            const auto isSameGroup{_groups[first] != 0 && _groups[first] == _groups[second]};
            if (second <= first || isSameGroup || _inverseMasses[first] + _inverseMasses[second] == 0.f) {
                return;
            }
            if (glm::distance(_positions[first], _positions[second]) <= _radii[first] + _radii[second] + margin) {
                _contactPairs.push_back({.First = first, .Second = second});
            }
        });
    }
}

void ParticleSolver::_solveContacts() {
    _touchingContacts.clear();
    // Particle against particle: a distance constraint that only pushes, when they are closer than their radii. The velocities are still
    // the ones of the free motion: what they were doing before the contact.
    for (const auto [first, second] : _contactPairs) {
        const auto difference{_positions[first] - _positions[second]};
        const auto length{glm::length(difference)};
        const auto minimum{_radii[first] + _radii[second]};
        if (length >= minimum || length < SamePlaceDistance) {
            continue;
        }
        const auto normal{difference / length};
        _touchingContacts.push_back({.First = first, .Second = second, .Normal = normal,
                                     .NormalSpeedBefore = glm::dot(normal, _velocities[first] - _velocities[second])});
        _push(first, second, normal, -(length - minimum) / (_inverseMasses[first] + _inverseMasses[second]));
    }

    // Particle against plane: the plane does not move, so the particle takes all the correction.
    for (const auto particle : _collidingParticles) {
        if (_inverseMasses[particle] == 0.f) {
            continue;
        }
        for (const auto& [normal, distance] : _planes) {
            const auto separation{glm::dot(normal, _positions[particle]) + distance - _radii[particle]};
            if (separation < 0.f) {
                _touchingContacts.push_back({.First = particle, .Second = StaticSide, .Normal = normal,
                                             .NormalSpeedBefore = glm::dot(normal, _velocities[particle])});
                _positions[particle] -= separation * normal;
                _corrections[particle] -= separation * normal;
            }
        }
    }
}

void ParticleSolver::_solveContactVelocities(const float substepSeconds) {
    // Slower impacts do not bounce: what the gravity adds in a couple of substeps. Otherwise a particle at rest on the floor, which the
    // gravity pushes into it at every substep, would bounce up by a little every time.
    const auto restingSpeed{2.f * glm::length(_settings.Gravity) * substepSeconds};
    for (const auto& [first, second, normal, normalSpeedBefore] : _touchingContacts) {
        const auto isStatic{second == StaticSide};
        const auto weightFirst{_inverseMasses[first]};
        const auto weightSecond{isStatic ? 0.f : _inverseMasses[second]};
        const auto normalSpeed{glm::dot(normal, _velocities[first] - (isStatic ? glm::vec3{0.f} : _velocities[second]))};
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
