#include "ParticleSolver.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>

ParticleSolver::ParticleSolver(const ParticleSolverSettings& settings) : _settings{settings} {}

uint32_t ParticleSolver::AddParticle(const glm::vec3 position, const float mass) {
    assert(mass > 0.f);
    const auto index{static_cast<uint32_t>(_positions.size())};
    _positions.push_back(position);
    _corrections.emplace_back(0.f);
    _velocities.emplace_back(0.f);
    _inverseMasses.push_back(1.f / mass);
    return index;
}

uint32_t ParticleSolver::AddFixedParticle(const glm::vec3 position) {
    const auto index{AddParticle(position, 1.f)};
    _inverseMasses[index] = 0.f;
    return index;
}

uint32_t ParticleSolver::AddDistanceConstraint(const DistanceConstraint& constraint) {
    assert(constraint.First < _positions.size() && constraint.Second < _positions.size());
    assert(constraint.RestLength >= 0.f && constraint.Compliance >= 0.f);
    _distanceConstraints.push_back(constraint);
    return static_cast<uint32_t>(_distanceConstraints.size() - 1);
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
        _integrate(substepSeconds);
        _solveDistanceConstraints(substepSeconds);
        _updateVelocities(substepSeconds);
    }
}

void ParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    // A fixed particle stays still.
    if (_inverseMasses[particle] > 0.f) {
        _velocities[particle] = velocity;
    }
}

float ParticleSolver::GetDistance(const uint32_t first, const uint32_t second) const {
    return glm::distance(_positions[first], _positions[second]);
}

void ParticleSolver::_integrate(const float substepSeconds) {
    for (std::size_t i{0}; i < _positions.size(); ++i) {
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
        // Two fixed particles, or two in the same place: no direction to push them along.
        if (weightSum == 0.f || length < 1e-9f) {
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
    for (std::size_t i{0}; i < _positions.size(); ++i) {
        _velocities[i] += _corrections[i] * inverseSubstep;
    }
}
