#include "GpuParticleSolver.h"

#include "Physics/Gpu/GpuParticleMirror.h"
#include "Physics/Gpu/GpuStepUniforms.h"
#include "Physics/Particles/ParticleConstants.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <cassert>
#include <cstddef>
#include <span>

namespace {

// The block PushConstants of ParticleCarry.glsl (std140): a number takes the four bytes after a vec3.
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
      _fixedMoves{device, spirvDirectory},
      _carryShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleCarry.spv")},
      _integrateShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleIntegrate.spv")},
      _velocityShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleVelocities.spv")},
      _stepBuffer{device, GpuBufferUsage::Uniform, sizeof(GpuStepUniforms)} {
    static_assert(VE::Particle::SamePlaceDistance == 1e-9f, "as in ParticleStep.glsl");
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
    _particles.Add(range, positions, inverseMasses, collision, group);
    _contacts.OnAdded(collision, count);
    _constraints.FreeParticleColors(range);
    return range;
}

void GpuParticleSolver::RemoveParticles(const ParticleRange particles) {
    // An object: its particles collide the same way.
    const GpuParticleMirror& mirror{_particles.GetMirror()};
    const ParticleCollision collision{.Radius = mirror.GetRadii()[particles.First],
                                      .WithEachOther = mirror.GetGroups()[particles.First] == 0,
                                      .SelfDistance = mirror.GetSelfDistances()[particles.First]};
    _contacts.OnRemoved(collision, particles.Count);
    _particles.Remove(particles);
    _fixedMoves.Remove(particles);
    _constraints.FreeParticleColors(particles);
    _particleRanges.Free(particles.First, particles.Count);
}

#pragma endregion

#pragma region Constraints

ConstraintRange GpuParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    return _constraints.Add(constraints, GetInverseMasses());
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
    const bool hasParticles{GetParticleCount() > 0};
    // Also when the step moves nothing: what is drawn between the two must not move either.
    if (hasParticles) {
        _particles.KeepPreviousPositions();
    }
    if (!(deltaSeconds > 0.f) || _settings.Substeps == 0) {
        _fixedMoves.Clear();
        return;
    }
    if (hasParticles) {
        _beginStep(deltaSeconds);
        for (uint32_t substep{1}; substep <= _settings.Substeps; ++substep) {
            _runSubstep(static_cast<float>(substep) / static_cast<float>(_settings.Substeps));
        }
        _fixedMoves.EndStep(_particles);
        _particles.MarkMoved();
    }
    // Also with nothing to simulate: the colliders still get to where they were moved to.
    _colliders.EndStep();
}

#pragma region Moving particles

void GpuParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    _particles.SetVelocity(particle, velocity);
}

void GpuParticleSolver::MoveFixedParticle(const uint32_t particle, const glm::vec3 position) {
    assert(GetInverseMasses()[particle] == 0.f);
    const auto start{_particles.GetMirror().GetPositions()[particle]};
    // Already there. (Assigned, not computed: the same place is the same number.)
    if (position != start) {
        _fixedMoves.Add(particle, start, position);
    }
}

void GpuParticleSolver::CarryParticles(const ParticleRange particles, const glm::vec3 pivot, const glm::quat rotation, const glm::vec3 translation) {
    // The moves of the fixed ones begin where they are carried to.
    assert(!_fixedMoves.ContainsAnyOf(particles));
    auto& commands{_device.GetCommands()};
    _particles.Bind();
    commands.Use(_carryShader);
    commands.SetPushConstants(CarryConstants{
        .Pivot = pivot, .FirstParticle = particles.First, .Translation = translation, .ParticleCount = particles.Count, .Rotation = rotation});
    _dispatch(particles.Count);
    // The fixed ones are known here without reading them back: where they are moved from.
    const auto inverseMasses{GetInverseMasses()};
    const auto positions{_particles.GetMirror().GetPositions()};
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        if (inverseMasses[i] == 0.f) {
            _particles.SetFixedPosition(i, pivot + rotation * (positions[i] - pivot) + translation);
        }
    }
    _particles.MarkMoved();
}

void GpuParticleSolver::Translate(const glm::vec3 offset) {
    _colliders.Translate(offset);
    _fixedMoves.Translate(offset);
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
    return _particles.GetMirror().GetRadii();
}

std::span<const float> GpuParticleSolver::GetInverseMasses() const {
    return _particles.GetMirror().GetInverseMasses();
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
}

void GpuParticleSolver::_beginStep(const float deltaSeconds) {
    _constraints.Upload();
    _fixedMoves.BeginStep();
    _colliders.BeginStep(deltaSeconds);

    const auto particleCount{static_cast<uint32_t>(GetParticleCount())};
    GpuStepUniforms uniforms{MakeStepUniforms(_settings, deltaSeconds)};
    uniforms.ParticleCount = particleCount;
    uniforms.MoveCount = _fixedMoves.GetCount();
    uniforms.PlaneCount = static_cast<uint32_t>(GetPlanes().size());
    uniforms.SolidCount = static_cast<uint32_t>(GetSolids().size());
    if (CanParticlesTouch()) {
        uniforms.Contacts = _contacts.PrepareStep(_particles.GetMirror());
    }
    _stepBuffer.Update(0, std::span{&uniforms, 1});

    _bind();
    _device.GetCommands().BindUniformBuffer(VE::Bindings::StepBinding, _stepBuffer);
    if (CanParticlesTouch()) {
        _dispatchCount += _contacts.FindSearchingParticles(particleCount);
        _bind();
    }
}

void GpuParticleSolver::_runSubstep(const float progress) {
    const auto particleCount{static_cast<uint32_t>(GetParticleCount())};
    _dispatchCount += _fixedMoves.Advance(progress);
    _colliders.Advance(progress);

    _device.GetCommands().Use(_integrateShader);
    _dispatch(particleCount);
    _dispatchCount += _constraints.Solve();
    if (CanParticlesTouch()) {
        _dispatchCount += _contacts.Solve(_particles);
        _bind();
    } else {
        _device.GetCommands().Use(_velocityShader);
        _dispatch(particleCount);
    }
}

void GpuParticleSolver::_dispatch(const uint32_t count) {
    _device.GetCommands().DispatchFor(count);
    ++_dispatchCount;
}

void GpuParticleSolver::_bind() const {
    _particles.Bind();
    _constraints.Bind();
    _fixedMoves.Bind();
    _colliders.Bind();
    _contacts.Bind();
}
