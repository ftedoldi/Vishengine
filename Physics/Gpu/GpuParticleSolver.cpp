#include "GpuParticleSolver.h"

#include "Physics/Gpu/GpuParticleShaders.h"
#include "Physics/Particles/ParticleConstants.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <span>

namespace {

// Of VE::Particle::LeavingSubsteps, for the overlaps between particles. See Docs/Physics.md.
constexpr float LeavingShare{0.25f};

// The blocks PushConstants of ParticleAnchors.glsl and ParticleCarry.glsl (std140).
struct AnchorConstants {
    float Progress{};
};

// A number takes the four bytes after a vec3, as in the block.
struct CarryConstants {
    glm::vec3 Pivot{};
    uint32_t FirstParticle{};
    glm::vec3 Translation{};
    uint32_t ParticleCount{};
    glm::quat Rotation{};
};

static_assert(offsetof(CarryConstants, FirstParticle) == 12 && offsetof(CarryConstants, Translation) == 16 &&
              offsetof(CarryConstants, ParticleCount) == 28 && offsetof(CarryConstants, Rotation) == 32 && sizeof(CarryConstants) == 48);

}

GpuParticleSolver::GpuParticleSolver(GpuDevice& device, const std::filesystem::path& spirvDirectory, const ParticleSolverSettings settings)
    : _device{device},
      _settings{settings},
      _particles{device},
      _constraints{device, spirvDirectory},
      _colliders{device},
      _contacts{device, spirvDirectory},
      _carryShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleCarry.spv")},
      _anchorShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleAnchors.spv")},
      _integrateShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleIntegrate.spv")},
      _velocityShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleVelocities.spv")},
      _stepBuffer{device, GpuBufferUsage::Uniform, sizeof(StepUniforms)},
      _fixedMoveBuffer{device, GpuBufferUsage::Storage, VE::GpuParticle::PlaceholderBytes} {
    static_assert(sizeof(FixedMove) == 32);
    static_assert(sizeof(StepUniforms) == 80 && offsetof(StepUniforms, ParticleCount) == 16 && offsetof(StepUniforms, StepSlack) == 76,
                  "as the std140 layout of the Step block of ParticleStep.glsl");
    static_assert(VE::Particle::SamePlaceDistance == 1e-9f, "as in ParticleStep.glsl");
    SetSettings(settings);
}

#pragma region Particles

ParticleRange GpuParticleSolver::AddParticles(const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses, const ParticleCollision collision) {
    assert(positions.size() == inverseMasses.size() && !positions.empty() && collision.Radius >= 0.f && collision.SelfDistance >= 0.f);
    assert(!(collision.WithEachOther && collision.SelfDistance > 0.f));
    const auto count{static_cast<uint32_t>(positions.size())};
    auto first{_particleRanges.Allocate(count)};
    if (!first) {
        const auto capacity{_particleRanges.GrowToFit(count)};
        _particles.Grow(capacity);
        _contacts.Grow(capacity);
        first = _particleRanges.Allocate(count);
    }
    const ParticleRange range{.First = *first, .Count = count};
    const auto group{collision.WithEachOther ? 0u : _nextGroup++};
    _particles.Add(range, positions, inverseMasses, collision.Radius, group, collision.SelfDistance);
    _contacts.OnAdded(collision, count);
    _constraints.FreeParticleColors(range);
    return range;
}

void GpuParticleSolver::RemoveParticles(const ParticleRange particles) {
    // An object: its particles collide the same way.
    const ParticleCollision collision{.Radius = _particles.GetRadii()[particles.First],
                                      .WithEachOther = _particles.GetGroups()[particles.First] == 0,
                                      .SelfDistance = _particles.GetSelfDistances()[particles.First]};
    _contacts.OnRemoved(collision, particles.Count);
    _particles.Remove(particles);
    _constraints.FreeParticleColors(particles);
    _particleRanges.Free(particles.First, particles.Count);
}

#pragma endregion

#pragma region Constraints

ConstraintRange GpuParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    return _constraints.Add(constraints, _particles.GetInverseMasses());
}

void GpuParticleSolver::RemoveDistanceConstraints(const ConstraintRange constraints) {
    _constraints.Remove(constraints);
}

#pragma endregion

#pragma region Colliders

void GpuParticleSolver::SetPlanes(const std::span<const Plane> planes) {
    _colliders.SetPlanes(planes);
}

void GpuParticleSolver::MovePlane(const uint32_t plane, const Plane& target) {
    _colliders.MovePlane(plane, target);
}

void GpuParticleSolver::SetSolids(const std::span<const Solid> solids) {
    _colliders.SetSolids(solids);
}

void GpuParticleSolver::MoveSolid(const uint32_t solid, const Solid& target) {
    _colliders.MoveSolid(solid, target);
}

#pragma endregion

void GpuParticleSolver::Step(const float deltaSeconds) {
    _dispatchCount = 0;
    const auto particleCount{static_cast<uint32_t>(_particles.GetCount())};
    // Also when the step moves nothing: what is drawn between the two must not move either.
    if (particleCount > 0) {
        _particles.KeepPreviousPositions();
    }
    if (!(deltaSeconds > 0.f) || _settings.Substeps == 0) {
        return;
    }
    // Nothing to simulate, but the colliders still get to where they were moved to.
    if (particleCount == 0) {
        _colliders.EndStep();
        return;
    }
    _constraints.Upload();
    const auto moveCount{static_cast<uint32_t>(_fixedMoves.size())};
    if (moveCount > 0) {
        _fixedMoveBuffer.SetData(_fixedMoves);
    }
    _colliders.BeginStep(deltaSeconds);
    _bind();

    // What is the same in every substep.
    const auto substepSeconds{deltaSeconds / static_cast<float>(_settings.Substeps)};
    const auto gravity{glm::length(_settings.Gravity)};
    const auto canParticlesTouch{_contacts.CanParticlesTouch()};
    _stepUniforms.SubstepSeconds = substepSeconds;
    _stepUniforms.ParticleCount = particleCount;
    _stepUniforms.MoveCount = moveCount;
    _stepUniforms.PlaneCount = static_cast<uint32_t>(_colliders.GetPlanes().size());
    _stepUniforms.SolidCount = static_cast<uint32_t>(_colliders.GetSolids().size());
    _stepUniforms.InverseSubstepSquared = 1.f / (substepSeconds * substepSeconds);
    _stepUniforms.Allowance = VE::Particle::LeavingSubsteps * gravity * substepSeconds * substepSeconds;
    _stepUniforms.RestingSpeed = VE::Particle::RestingSubsteps * gravity * substepSeconds;
    _stepUniforms.LeavingLimit = LeavingShare * VE::Particle::LeavingSubsteps * gravity * substepSeconds * substepSeconds;
    _stepUniforms.StepSeconds = deltaSeconds;
    _stepUniforms.StepSlack = gravity * deltaSeconds * deltaSeconds;
    if (canParticlesTouch) {
        const auto sizes{_contacts.PrepareStep(_particles.GetRadii(), _particles.GetSelfDistances())};
        _stepUniforms.InverseCellSize = sizes.InverseCellSize;
        _stepUniforms.SlotMask = sizes.SlotMask;
        _stepUniforms.LargestRadius = sizes.LargestRadius;
        _stepUniforms.InverseRegionSize = sizes.InverseRegionSize;
    }
    auto& commands{_device.GetCommands()};
    _stepBuffer.Update(0, std::span{&_stepUniforms, 1});
    commands.BindUniformBuffer(VE::Bindings::StepBinding, _stepBuffer);
    if (canParticlesTouch) {
        _dispatchCount += _contacts.FindSearchingParticles(particleCount);
        _bind();
    }

    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        if (moveCount > 0) {
            commands.Use(_anchorShader);
            commands.SetPushConstants(AnchorConstants{.Progress = progress});
            _dispatch(moveCount);
        }
        _colliders.Advance(progress);

        commands.Use(_integrateShader);
        _dispatch(particleCount);

        _dispatchCount += _constraints.Solve();

        if (canParticlesTouch) {
            _dispatchCount += _contacts.Solve(_particles);
            _bind();
        } else {
            commands.Use(_velocityShader);
            _dispatch(particleCount);
        }
    }

    _colliders.EndStep();
    // The fixed particles that moved are where they had to go: the mirror knows it without reading them back.
    for (const auto& move : _fixedMoves) {
        _particles.SetFixedPosition(move.Particle, move.Target);
    }
    _fixedMoves.clear();
    _particles.MarkMoved();
}

#pragma region Moving particles

void GpuParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    _particles.SetVelocity(particle, velocity);
}

void GpuParticleSolver::MoveFixedParticle(const uint32_t particle, const glm::vec3 position) {
    assert(_particles.GetInverseMasses()[particle] == 0.f);
    assert(_fixedMoves.empty() || _fixedMoves.back().Particle != particle);
    const auto start{_particles.GetKnownPositions()[particle]};
    // Already there. (Assigned, not computed: the same place is the same number.)
    if (position != start) {
        _fixedMoves.push_back({.Start = start, .Particle = particle, .Target = position});
    }
}

void GpuParticleSolver::CarryParticles(const ParticleRange particles, const glm::vec3 pivot, const glm::quat rotation, const glm::vec3 translation) {
    // From where they are carried to: none is already on its way.
    assert(std::ranges::none_of(_fixedMoves, [&](const FixedMove& move) {
        return move.Particle >= particles.First && move.Particle < particles.First + particles.Count;
    }));
    auto& commands{_device.GetCommands()};
    _particles.Bind();
    commands.Use(_carryShader);
    commands.SetPushConstants(CarryConstants{
        .Pivot = pivot, .FirstParticle = particles.First, .Translation = translation, .ParticleCount = particles.Count, .Rotation = rotation});
    _dispatch(particles.Count);
    // The fixed ones are known here without reading them back: where they are moved from.
    const auto inverseMasses{_particles.GetInverseMasses()};
    const auto positions{_particles.GetKnownPositions()};
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        if (inverseMasses[i] == 0.f) {
            _particles.SetFixedPosition(i, pivot + rotation * (positions[i] - pivot) + translation);
        }
    }
    _particles.MarkMoved();
}

void GpuParticleSolver::Translate(const glm::vec3 offset) {
    _colliders.Translate(offset);
    for (auto& move : _fixedMoves) {
        move.Start += offset;
        move.Target += offset;
    }
    _particles.Translate(offset);
}

#pragma endregion

#pragma region Reading back

std::span<const glm::vec3> GpuParticleSolver::ReadPositions() {
    return _particles.ReadPositions();
}

std::span<const glm::vec3> GpuParticleSolver::ReadPreviousPositions() {
    return _particles.ReadPreviousPositions();
}

std::vector<glm::vec3> GpuParticleSolver::ReadVelocities() const {
    return _particles.ReadVelocities();
}

uint32_t GpuParticleSolver::ReadSearchedParticleCount() const {
    return _contacts.ReadSearchedParticleCount(_particles);
}

#pragma endregion

#pragma region Getters

std::span<const Plane> GpuParticleSolver::GetPlanes() const {
    return _colliders.GetPlanes();
}

std::span<const Solid> GpuParticleSolver::GetSolids() const {
    return _colliders.GetSolids();
}

const GpuBuffer& GpuParticleSolver::GetPositionBuffer() const {
    return _particles.GetPositionBuffer();
}

const GpuBuffer& GpuParticleSolver::GetPreviousPositionBuffer() const {
    return _particles.GetPreviousPositionBuffer();
}

const GpuBuffer& GpuParticleSolver::GetVelocityBuffer() const {
    return _particles.GetVelocityBuffer();
}

const GpuBuffer& GpuParticleSolver::GetDrawnConstraintBuffer() {
    return _constraints.GetDrawnBuffer();
}

std::span<const float> GpuParticleSolver::GetRadii() const {
    return _particles.GetRadii();
}

std::span<const float> GpuParticleSolver::GetInverseMasses() const {
    return _particles.GetInverseMasses();
}

std::span<const DistanceConstraint> GpuParticleSolver::GetDistanceConstraints() const {
    return _constraints.Get();
}

uint32_t GpuParticleSolver::GetConstraintColorCount() const {
    return _constraints.GetColorCount();
}

std::size_t GpuParticleSolver::GetParticleCount() const {
    return _particles.GetCount();
}

const ParticleSolverSettings& GpuParticleSolver::GetSettings() const {
    return _settings;
}

uint32_t GpuParticleSolver::GetDispatchCount() const {
    return _dispatchCount;
}

bool GpuParticleSolver::CanParticlesTouch() const {
    return _contacts.CanParticlesTouch();
}

uint32_t GpuParticleSolver::GetReadCount() const {
    return _particles.GetReadCount();
}

#pragma endregion

void GpuParticleSolver::SetSettings(const ParticleSolverSettings settings) {
    _settings = settings;
    _stepUniforms.Gravity = settings.Gravity;
    _stepUniforms.Restitution = settings.Restitution;
    _stepUniforms.Friction = settings.Friction;
}

void GpuParticleSolver::_dispatch(const uint32_t count) {
    VE::GpuParticle::Dispatch(_device.GetCommands(), count);
    ++_dispatchCount;
}

void GpuParticleSolver::_bind() const {
    _particles.Bind();
    _constraints.Bind();
    _device.GetCommands().BindStorageBuffer(VE::Bindings::ParticleFixedMoveBinding, _fixedMoveBuffer);
    _colliders.Bind();
    _contacts.Bind();
}
