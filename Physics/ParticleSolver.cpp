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
    return *_particleRanges.Allocate(count);
}

uint32_t ParticleSolver::_allocateConstraints(const uint32_t count) {
    if (const auto first{_constraintRanges.Allocate(count)}) {
        return *first;
    }
    _distanceConstraints.resize(GrowFor(_constraintRanges, count), FreeConstraint);
    return *_constraintRanges.Allocate(count);
}

ParticleRange ParticleSolver::AddParticles(const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses) {
    assert(positions.size() == inverseMasses.size() && !positions.empty());
    const auto count{static_cast<uint32_t>(positions.size())};
    const ParticleRange range{.First = _allocateParticles(count), .Count = count};
    for (uint32_t i{0}; i < count; ++i) {
        assert(inverseMasses[i] >= 0.f);
        _positions[range.First + i] = positions[i];
        _velocities[range.First + i] = glm::vec3{0.f};
        _corrections[range.First + i] = glm::vec3{0.f};
        _inverseMasses[range.First + i] = inverseMasses[i];
    }
    return range;
}

void ParticleSolver::RemoveParticles(const ParticleRange particles) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _velocities[i] = glm::vec3{0.f};
        _inverseMasses[i] = 0.f;
    }
    _particleRanges.Free(particles.First, particles.Count);
}

ConstraintRange ParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    assert(!constraints.empty());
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
    std::fill_n(_distanceConstraints.begin() + constraints.First, constraints.Count, FreeConstraint);
    _constraintRanges.Free(constraints.First, constraints.Count);
}

uint32_t ParticleSolver::AddParticle(const glm::vec3 position, const float mass) {
    assert(mass > 0.f);
    const auto inverseMass{1.f / mass};
    return AddParticles({&position, 1}, {&inverseMass, 1}).First;
}

uint32_t ParticleSolver::AddFixedParticle(const glm::vec3 position) {
    constexpr float inverseMass{0.f};
    return AddParticles({&position, 1}, {&inverseMass, 1}).First;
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
    const auto substepSeconds{deltaSeconds / static_cast<float>(_settings.Substeps)};
    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        for (const auto& [particle, start, target] : _fixedParticleMoves) {
            _positions[particle] = glm::mix(start, target, progress);
        }
        _integrate(substepSeconds);
        _solveDistanceConstraints(substepSeconds);
        _updateVelocities(substepSeconds);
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
        const auto deltaLambda{-error / (weightSum + compliance / substepSquared)};
        const auto correctionFirst{weightFirst * deltaLambda * direction};
        const auto correctionSecond{-weightSecond * deltaLambda * direction};
        _positions[first] += correctionFirst;
        _positions[second] += correctionSecond;
        _corrections[first] += correctionFirst;
        _corrections[second] += correctionSecond;
    }
}

void ParticleSolver::_updateVelocities(const float substepSeconds) {
    const auto inverseSubstep{1.f / substepSeconds};
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _velocities[i] += _corrections[i] * inverseSubstep;
    }
}
