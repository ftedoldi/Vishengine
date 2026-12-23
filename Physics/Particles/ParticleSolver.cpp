#include "ParticleSolver.h"

#include "Physics/Constraints/ConstraintConstants.h"
#include "Physics/Contacts/ContactSubstep.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"
#include "Threading/ThreadUtils.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>

namespace {

// Particles moved by a single task: enough to make up for the cost of starting it. See "Several threads" in Docs/Physics.md.
constexpr std::size_t ParticleChunkSize{1024};

// The same for the constraints of a color.
constexpr std::size_t ConstraintChunkSize{256};

}

ParticleSolver::ParticleSolver(const ParticleSolverSettings settings, ThreadPool* const threadPool)
    : _settings{settings}, _threadPool{threadPool}, _contactFinder{threadPool}, _contactSolver{threadPool} {}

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
    _constraints.FreeParticleColors(range);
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
    _constraints.FreeParticleColors(particles);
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
    return _constraints.Add(constraints, _particles.InverseMasses);
}

void ParticleSolver::RemoveDistanceConstraints(const ConstraintRange constraints) {
    _constraints.Remove(constraints);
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
    const ContactParticles contactParticles{.Positions = _particles.Positions, .Corrections = _particles.Corrections, .Velocities = _particles.Velocities,
                                            .InverseMasses = _particles.InverseMasses, .Radii = _particles.Radii, .SelfDistances = _particles.SelfDistances};
    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        for (const auto& [particle, start, target] : _fixedParticleMoves) {
            _particles.Positions[particle] = glm::mix(start, target, progress);
        }
        _planes.Advance(progress);
        _solids.Advance(progress);
        _integrate(substepSeconds);
        _solveDistanceConstraints(substepSeconds);
        _contactSolver.Solve(contactParticles, _planes, _solids, _settings, substepSeconds);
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

void ParticleSolver::CarryParticles(const ParticleRange particles, const glm::vec3 pivot, const glm::quat rotation, const glm::vec3 translation) {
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

std::size_t ParticleSolver::GetContactPairCount() const {
    return _contactFinder.GetFound().Pairs.size();
}

std::size_t ParticleSolver::GetSearchedParticleCount() const {
    return _contactFinder.GetSearchedParticleCount();
}

std::span<const DistanceConstraint> ParticleSolver::GetDistanceConstraints() const {
    return _constraints.Get();
}

std::span<const uint8_t> ParticleSolver::GetConstraintColors() const {
    return _constraints.GetColors();
}

uint32_t ParticleSolver::GetConstraintColorCount() const {
    return _constraints.GetColorCount();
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
    // Not the free places after the last particle: see "Lifetime of an object" in Docs/Physics.md.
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

void ParticleSolver::_solveDistanceConstraints(const float substepSeconds) {
    // Gauss-Seidel, color after color: two constraints of a color move no particle in common, so threads can share them.
    const auto sorted{_constraints.SortByColor()};
    for (uint32_t color{0}; color < VE::Constraint::SerialColor; ++color) {
        const auto constraints{sorted.GetColor(color)};
        VE::ThreadUtils::ForEachChunk(_threadPool, constraints.size(), ConstraintChunkSize, [&](const std::size_t begin, const std::size_t end) {
            _solveInOrder(constraints.subspan(begin, end - begin), substepSeconds);
        });
    }
    _solveInOrder(sorted.GetColor(VE::Constraint::SerialColor), substepSeconds);
}

void ParticleSolver::_solveInOrder(const std::span<const DistanceConstraint> constraints, const float substepSeconds) {
    const auto substepSquared{substepSeconds * substepSeconds};
    for (const auto& [first, second, restLength, compliance] : constraints) {
        // More than 0: two fixed particles have no color.
        const auto weightSum{_particles.InverseMasses[first] + _particles.InverseMasses[second]};
        const auto difference{_particles.Positions[first] - _particles.Positions[second]};
        const auto length{glm::length(difference)};
        if (length < VE::Particle::SamePlaceDistance) {
            continue;
        }
        const auto error{length - restLength};
        const auto direction{difference / length};
        // XPBD delta lambda, one correction per substep: lambda starts from 0.
        _push(first, second, direction, -error / (weightSum + compliance / substepSquared));
    }
}

void ParticleSolver::_push(const uint32_t first, const uint32_t second, const glm::vec3 direction, const float deltaLambda) {
    // A fixed particle is not written: another constraint of the color may hold onto it, in another thread.
    if (_particles.InverseMasses[first] > 0.f) {
        const auto correction{_particles.InverseMasses[first] * deltaLambda * direction};
        _particles.Positions[first] += correction;
        _particles.Corrections[first] += correction;
    }
    if (_particles.InverseMasses[second] > 0.f) {
        const auto correction{-_particles.InverseMasses[second] * deltaLambda * direction};
        _particles.Positions[second] += correction;
        _particles.Corrections[second] += correction;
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
