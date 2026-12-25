#include "ParticleSolver.h"

#include "Physics/Particles/SubstepParticles.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"
#include "Threading/ThreadUtils.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>

namespace {

// Particles moved by a single task: enough to make up for the cost of starting it. See "Several threads" in Docs/Physics.md.
constexpr std::size_t ParticleChunkSize{1024};

}

ParticleSolver::ParticleSolver(const ParticleSolverSettings settings, ThreadPool* const threadPool)
    : _settings{settings}, _threadPool{threadPool}, _constraintSolver{threadPool}, _contactFinder{threadPool}, _contactSolver{threadPool} {}

#pragma region Particles

ParticleRange ParticleSolver::AddParticles(const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses, const ParticleCollision collision) {
    assert(positions.size() == inverseMasses.size() && !positions.empty() && collision.IsValid());
    const auto count{static_cast<uint32_t>(positions.size())};
    const ParticleRange range{.First = _allocateParticles(count), .Count = count};
    const auto group{collision.WithEachOther ? 0u : _nextGroup++};
    for (uint32_t i{0}; i < count; ++i) {
        assert(inverseMasses[i] >= 0.f);
        _particles.Positions[range.First + i] = positions[i];
        _particles.Velocities[range.First + i] = glm::vec3{0.f};
        _particles.Corrections[range.First + i] = glm::vec3{0.f};
        _particles.InverseMasses[range.First + i] = inverseMasses[i];
        _particles.Radii[range.First + i] = collision.Radius;
        _particles.Groups[range.First + i] = group;
        _particles.RestPositions[range.First + i] = positions[i];
        _particles.SelfDistances[range.First + i] = collision.SelfDistance;
    }
    if (collision.SelfDistance > 0.f) {
        _selfObjects.push_back(range);
    }
    _constraintSolver.FreeParticleColors(range);
    return range;
}

void ParticleSolver::RemoveParticles(const ParticleRange particles) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _particles.Velocities[i] = glm::vec3{0.f};
        _particles.InverseMasses[i] = 0.f;
        _particles.Radii[i] = 0.f;
        _particles.Groups[i] = 0;
        _particles.SelfDistances[i] = 0.f;
    }
    std::erase_if(_selfObjects, [&](const ParticleRange object) { return object.First == particles.First; });
    // Or they would move what takes their places.
    std::erase_if(_fixedParticleMoves, [&](const FixedParticleMove& move) { return particles.Contains(move.Particle); });
    _constraintSolver.FreeParticleColors(particles);
    _particleRanges.Free(particles.First, particles.Count);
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

#pragma endregion

#pragma region Constraints

ConstraintRange ParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    return _constraintSolver.Add(constraints, _particles.InverseMasses);
}

void ParticleSolver::RemoveDistanceConstraints(const ConstraintRange constraints) {
    _constraintSolver.Remove(constraints);
}

uint32_t ParticleSolver::AddDistanceConstraint(const DistanceConstraint constraint) {
    return AddDistanceConstraints({&constraint, 1}).First;
}

uint32_t ParticleSolver::AddDistanceConstraint(const uint32_t first, const uint32_t second, const float compliance) {
    return AddDistanceConstraint({.First = first, .Second = second, .RestLength = GetDistance(first, second), .Compliance = compliance});
}

#pragma endregion

#pragma region Colliders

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

#pragma endregion

void ParticleSolver::Step(const float deltaSeconds) {
    if (!(deltaSeconds > 0.f) || _settings.Substeps == 0) {
        // Who holds the fixed particles sends them again before each step: kept, the moves would pile up.
        _fixedParticleMoves.clear();
        return;
    }
    _contactFinder.Find(_particles, GetUsedParticleEnd(), _fixedParticleMoves, _selfObjects, _planes, _solids, _settings, deltaSeconds);
    _contactSolver.BeginStep(_contactFinder.GetFound(), _particles.InverseMasses);
    _planes.BeginStep(deltaSeconds);
    _solids.BeginStep(deltaSeconds);

    const auto substepSeconds{deltaSeconds / static_cast<float>(_settings.Substeps)};
    const SubstepParticles particles{.Positions = _particles.Positions, .Corrections = _particles.Corrections, .Velocities = _particles.Velocities,
                                     .InverseMasses = _particles.InverseMasses, .Radii = _particles.Radii, .SelfDistances = _particles.SelfDistances};
    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        for (const auto& [particle, start, target] : _fixedParticleMoves) {
            _particles.Positions[particle] = glm::mix(start, target, progress);
        }
        _planes.Advance(progress);
        _solids.Advance(progress);
        _integrate(substepSeconds);
        _constraintSolver.Solve(particles, substepSeconds);
        _contactSolver.Solve(particles, _planes, _solids, _settings, substepSeconds);
        _updateVelocities(substepSeconds);
        _contactSolver.SolveVelocities(_particles.Velocities, _particles.InverseMasses, _settings, substepSeconds);
    }
    _fixedParticleMoves.clear();
    _planes.EndStep();
    _solids.EndStep();
}

#pragma region Moving particles

void ParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    // A fixed particle stays still.
    if (_particles.InverseMasses[particle] > 0.f) {
        _particles.Velocities[particle] = velocity;
    }
}

void ParticleSolver::MoveFixedParticle(const uint32_t particle, const glm::vec3 position) {
    assert(_particles.InverseMasses[particle] == 0.f);
    _fixedParticleMoves.push_back({.Particle = particle, .Start = _particles.Positions[particle], .Target = position});
}

void ParticleSolver::TeleportParticles(const ParticleRange particles, const glm::vec3 pivot, const glm::quat rotation, const glm::vec3 translation) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _particles.Positions[i] = pivot + rotation * (_particles.Positions[i] - pivot) + translation;
        _particles.Velocities[i] = rotation * _particles.Velocities[i];
    }
}

void ParticleSolver::SetPosition(const uint32_t particle, const glm::vec3 position) {
    _particles.Positions[particle] = position;
}

void ParticleSolver::Translate(const glm::vec3 offset) {
    for (auto& position : _particles.Positions) {
        position += offset;
    }
    for (auto& move : _fixedParticleMoves) {
        move.Start += offset;
        move.Target += offset;
    }
    _planes.Translate(offset);
    _solids.Translate(offset);
}

#pragma endregion

#pragma region Getters

std::span<const Plane> ParticleSolver::GetPlanes() const {
    return _planes.Get();
}

std::span<const Solid> ParticleSolver::GetSolids() const {
    return _solids.Get();
}

float ParticleSolver::GetDistance(const uint32_t first, const uint32_t second) const {
    return glm::distance(_particles.Positions[first], _particles.Positions[second]);
}

std::span<const glm::vec3> ParticleSolver::GetPositions() const {
    return _particles.Positions;
}

std::span<const glm::vec3> ParticleSolver::GetVelocities() const {
    return _particles.Velocities;
}

std::span<const float> ParticleSolver::GetRadii() const {
    return _particles.Radii;
}

std::size_t ParticleSolver::GetCandidatePairCount() const {
    return _contactFinder.GetFound().Pairs.size();
}

std::size_t ParticleSolver::GetCandidateParticleCount() const {
    return _contactFinder.GetCandidateParticleCount();
}

std::span<const DistanceConstraint> ParticleSolver::GetDistanceConstraints() const {
    return _constraintSolver.GetConstraints().Get();
}

std::span<const uint8_t> ParticleSolver::GetConstraintColors() const {
    return _constraintSolver.GetConstraints().GetColors();
}

uint32_t ParticleSolver::GetConstraintColorCount() const {
    return _constraintSolver.GetConstraints().GetColorCount();
}

std::span<const float> ParticleSolver::GetInverseMasses() const {
    return _particles.InverseMasses;
}

std::size_t ParticleSolver::GetParticleCount() const {
    return _particles.Positions.size();
}

std::size_t ParticleSolver::GetUsedParticleEnd() const {
    return _particleRanges.GetUsedEnd();
}

const ParticleSolverSettings& ParticleSolver::GetSettings() const {
    return _settings;
}

#pragma endregion

void ParticleSolver::SetSettings(const ParticleSolverSettings settings) {
    _settings = settings;
}

uint32_t ParticleSolver::_allocateParticles(const uint32_t count) {
    if (const auto first{_particleRanges.Allocate(count)}) {
        return *first;
    }
    _particles.Resize(_particleRanges.GrowToFit(count));
    return *_particleRanges.Allocate(count);
}

void ParticleSolver::_integrate(const float substepSeconds) {
    // Not the free places after the last particle: a large object that was removed leaves many.
    VE::ThreadUtils::ForEachChunk(_threadPool, GetUsedParticleEnd(), ParticleChunkSize,
                                  [this, substepSeconds](const std::size_t begin, const std::size_t end) { _integrateChunk(begin, end, substepSeconds); });
}

void ParticleSolver::_integrateChunk(const std::size_t begin, const std::size_t end, const float substepSeconds) {
    for (auto i{begin}; i < end; ++i) {
        _particles.Corrections[i] = glm::vec3{0.f};
        if (_particles.InverseMasses[i] > 0.f) {
            _particles.Velocities[i] += _settings.Gravity * substepSeconds;
            // See SelfTravelShare.
            if (const auto selfDistance{_particles.SelfDistances[i]}; selfDistance > 0.f) {
                const auto limit{VE::Particle::SelfTravelShare * selfDistance / substepSeconds};
                if (const auto speed{glm::length(_particles.Velocities[i])}; speed > limit) {
                    _particles.Velocities[i] *= limit / speed;
                }
            }
            _particles.Positions[i] += _particles.Velocities[i] * substepSeconds;
        }
    }
}

void ParticleSolver::_updateVelocities(const float substepSeconds) {
    const auto inverseSubstep{1.f / substepSeconds};
    VE::ThreadUtils::ForEachChunk(_threadPool, GetUsedParticleEnd(), ParticleChunkSize, [this, inverseSubstep](const std::size_t begin, const std::size_t end) {
        for (auto i{begin}; i < end; ++i) {
            _particles.Velocities[i] += _particles.Corrections[i] * inverseSubstep;
        }
    });
}
