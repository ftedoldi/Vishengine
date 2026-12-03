#include "GpuParticleSolver.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>

namespace {

// As local_size_x in the shaders.
constexpr uint32_t GroupSize{64};

// Where the shaders find each buffer.
constexpr GLuint PositionBinding{0};
constexpr GLuint VelocityBinding{1};
constexpr GLuint CorrectionBinding{2};
constexpr GLuint ConstraintBinding{3};
constexpr GLuint FixedMoveBinding{4};
constexpr GLuint PlaneBinding{5};

// What the shaders read each as.
static_assert(sizeof(DistanceConstraint) == 16);
static_assert(sizeof(glm::vec4) == 16);

// Replaces what a buffer holds.
template<typename Element>
void Send(const GLuint buffer, const std::span<const Element> elements) {
    glNamedBufferData(buffer, static_cast<GLsizeiptr>(elements.size_bytes()), elements.data(), GL_DYNAMIC_DRAW);
}

// Sends the elements of a buffer of the particles from first on.
void SendParticles(const GLuint buffer, const uint32_t first, const std::span<const glm::vec4> elements) {
    glNamedBufferSubData(buffer, static_cast<GLintptr>(first * sizeof(glm::vec4)), static_cast<GLsizeiptr>(elements.size_bytes()), elements.data());
}

}

GpuParticleSolver::GpuParticleSolver(const std::filesystem::path& shadersDirectory, const ParticleSolverSettings settings)
    : _settings{settings},
      _anchorShader{shadersDirectory / "ParticleAnchors.glsl"},
      _integrateShader{shadersDirectory / "ParticleIntegrate.glsl"},
      _constraintShader{shadersDirectory / "ParticleConstraints.glsl"},
      _velocityShader{shadersDirectory / "ParticleVelocities.glsl"} {
    static_assert(sizeof(FixedMove) == 32);
    // The buffers of the particles are made when the first ones are added. The others have a place from the start, so that they can
    // be bound when they hold nothing.
    for (auto* const buffer : {&_constraintBuffer, &_fixedMoveBuffer, &_planeBuffer}) {
        glCreateBuffers(1, buffer);
        glNamedBufferData(*buffer, sizeof(FixedMove), nullptr, GL_DYNAMIC_DRAW);
    }
}

GpuParticleSolver::~GpuParticleSolver() {
    for (const auto buffer : {_positionBuffer, _previousPositionBuffer, _velocityBuffer, _correctionBuffer, _constraintBuffer, _fixedMoveBuffer, _planeBuffer}) {
        glDeleteBuffers(1, &buffer);
    }
}

void GpuParticleSolver::_growParticles(const uint32_t capacity) {
    const auto oldBytes{static_cast<GLsizeiptr>(_positions.size() * sizeof(glm::vec4))};
    const auto newBytes{static_cast<GLsizeiptr>(capacity * sizeof(glm::vec4))};
    for (auto* const buffer : {&_positionBuffer, &_previousPositionBuffer, &_velocityBuffer, &_correctionBuffer}) {
        GLuint grown{};
        glCreateBuffers(1, &grown);
        glNamedBufferStorage(grown, newBytes, nullptr, GL_DYNAMIC_STORAGE_BIT);
        if (oldBytes > 0) {
            glCopyNamedBufferSubData(*buffer, grown, 0, 0, oldBytes);
        }
        // The new places: zeros, which are still, fixed particles that do not collide.
        glClearNamedBufferSubData(grown, GL_RGBA32F, oldBytes, newBytes - oldBytes, GL_RGBA, GL_FLOAT, nullptr);
        glDeleteBuffers(1, buffer);
        *buffer = grown;
    }
    _positions.resize(capacity, glm::vec3{0.f});
    _previousPositions.resize(capacity, glm::vec3{0.f});
    _inverseMasses.resize(capacity, 0.f);
    _radii.resize(capacity, 0.f);
}

void GpuParticleSolver::_uploadParticles(const ParticleRange particles) {
    _transfer.resize(particles.Count);
    for (uint32_t i{0}; i < particles.Count; ++i) {
        _transfer[i] = glm::vec4{_positions[particles.First + i], _inverseMasses[particles.First + i]};
    }
    SendParticles(_positionBuffer, particles.First, _transfer);
    // Nothing before: what is drawn between the two is where they are.
    SendParticles(_previousPositionBuffer, particles.First, _transfer);
    if (!_arePreviousPositionsStale) {
        std::ranges::copy_n(_positions.begin() + particles.First, particles.Count, _previousPositions.begin() + particles.First);
    }
    for (uint32_t i{0}; i < particles.Count; ++i) {
        _transfer[i] = glm::vec4{0.f, 0.f, 0.f, _radii[particles.First + i]};
    }
    SendParticles(_velocityBuffer, particles.First, _transfer);
}

ParticleRange GpuParticleSolver::AddParticles(const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses, const ParticleCollision collision) {
    assert(positions.size() == inverseMasses.size() && !positions.empty() && collision.Radius >= 0.f);
    // Not here yet: see the class comment.
    assert(!collision.WithEachOther);
    const auto count{static_cast<uint32_t>(positions.size())};
    auto first{_particleRanges.Allocate(count)};
    if (!first) {
        _growParticles(_particleRanges.GrowToFit(count));
        first = _particleRanges.Allocate(count);
    }
    const ParticleRange range{.First = *first, .Count = count};
    for (uint32_t i{0}; i < count; ++i) {
        assert(inverseMasses[i] >= 0.f);
        _positions[range.First + i] = positions[i];
        _inverseMasses[range.First + i] = inverseMasses[i];
        _radii[range.First + i] = collision.Radius;
    }
    _constraints.ForgetParticles(range);
    _uploadParticles(range);
    return range;
}

void GpuParticleSolver::RemoveParticles(const ParticleRange particles) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _inverseMasses[i] = 0.f;
        _radii[i] = 0.f;
    }
    _constraints.ForgetParticles(particles);
    _uploadParticles(particles);
    _particleRanges.Free(particles.First, particles.Count);
}

ConstraintRange GpuParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    return _constraints.Add(constraints, _inverseMasses);
}

void GpuParticleSolver::RemoveDistanceConstraints(const ConstraintRange constraints) {
    _constraints.Remove(constraints);
}

void GpuParticleSolver::SetPlanes(const std::span<const Plane> planes) {
    _planes.Set(planes);
}

void GpuParticleSolver::MovePlane(const uint32_t plane, const Plane& target) {
    _planes.Move(plane, target);
}

void GpuParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    // A fixed particle stays still.
    if (_inverseMasses[particle] > 0.f) {
        const glm::vec4 velocityAndRadius{velocity, _radii[particle]};
        SendParticles(_velocityBuffer, particle, {&velocityAndRadius, 1});
    }
}

void GpuParticleSolver::MoveFixedParticle(const uint32_t particle, const glm::vec3 position) {
    assert(_inverseMasses[particle] == 0.f);
    assert(_fixedMoves.empty() || _fixedMoves.back().Particle != particle);
    // Already there: nothing to send, and no shader to run for it. (Assigned, not computed: the same place is the same number.)
    if (position != _positions[particle]) {
        _fixedMoves.push_back({.Start = _positions[particle], .Particle = particle, .Target = position});
    }
}

void GpuParticleSolver::Translate(const glm::vec3 offset) {
    _planes.Translate(offset);
    for (auto& move : _fixedMoves) {
        move.Start += offset;
        move.Target += offset;
    }
    if (_positions.empty()) {
        return;
    }
    // Moved here, where a sum of floats is the same as on the other solver, and sent back: it happens when the origin changes, not
    // at every frame.
    static_cast<void>(ReadPositions());
    _transfer.resize(_positions.size());
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _positions[i] += offset;
        _transfer[i] = glm::vec4{_positions[i], _inverseMasses[i]};
    }
    SendParticles(_positionBuffer, 0, _transfer);
    static_cast<void>(ReadPreviousPositions());
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _previousPositions[i] += offset;
        _transfer[i] = glm::vec4{_previousPositions[i], _inverseMasses[i]};
    }
    SendParticles(_previousPositionBuffer, 0, _transfer);
}

std::span<const glm::vec3> GpuParticleSolver::ReadPositions() {
    if (_arePositionsStale) {
        _transfer.resize(_positions.size());
        glGetNamedBufferSubData(_positionBuffer, 0, static_cast<GLsizeiptr>(_transfer.size() * sizeof(glm::vec4)), _transfer.data());
        std::ranges::transform(_transfer, _positions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePositionsStale = false;
        ++_readCount;
    }
    return _positions;
}

std::span<const glm::vec3> GpuParticleSolver::ReadPreviousPositions() {
    if (_arePreviousPositionsStale) {
        _transfer.resize(_previousPositions.size());
        glGetNamedBufferSubData(_previousPositionBuffer, 0, static_cast<GLsizeiptr>(_transfer.size() * sizeof(glm::vec4)), _transfer.data());
        std::ranges::transform(_transfer, _previousPositions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePreviousPositionsStale = false;
        ++_readCount;
    }
    return _previousPositions;
}

std::vector<glm::vec3> GpuParticleSolver::ReadVelocities() const {
    std::vector<glm::vec4> velocitiesAndRadii(_positions.size());
    if (!velocitiesAndRadii.empty()) {
        glGetNamedBufferSubData(_velocityBuffer, 0, static_cast<GLsizeiptr>(velocitiesAndRadii.size() * sizeof(glm::vec4)), velocitiesAndRadii.data());
    }
    std::vector<glm::vec3> velocities(velocitiesAndRadii.size());
    std::ranges::transform(velocitiesAndRadii, velocities.begin(), [](const glm::vec4 velocityAndRadius) { return glm::vec3{velocityAndRadius}; });
    return velocities;
}

void GpuParticleSolver::_uploadPlanes() {
    const auto planes{_planes.Get()};
    if (planes.empty()) {
        return;
    }
    const auto speeds{_planes.GetSpeeds()};
    // Two elements for each: see MovingPlane in ParticleVelocities.glsl.
    _transfer.resize(planes.size() * 2);
    for (auto plane{0uz}; plane < planes.size(); ++plane) {
        _transfer[plane * 2] = glm::vec4{planes[plane].Normal, planes[plane].Distance};
        _transfer[plane * 2 + 1] = glm::vec4{speeds[plane].Gradient, speeds[plane].Offset};
    }
    Send<glm::vec4>(_planeBuffer, _transfer);
}

void GpuParticleSolver::_dispatch(const uint32_t count) {
    glDispatchCompute((count + GroupSize - 1) / GroupSize, 1, 1);
    // The next one reads what this one wrote.
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    ++_dispatchCount;
}

void GpuParticleSolver::Step(const float deltaSeconds) {
    _dispatchCount = 0;
    const auto particleCount{static_cast<uint32_t>(_positions.size())};
    // Where the particles are before the step, also of one that moves nothing: what is drawn between there and where they are does
    // not move either.
    if (particleCount > 0) {
        glCopyNamedBufferSubData(_positionBuffer, _previousPositionBuffer, 0, 0, static_cast<GLsizeiptr>(particleCount * sizeof(glm::vec4)));
        _arePreviousPositionsStale = true;
    }
    if (!(deltaSeconds > 0.f) || _settings.Substeps == 0) {
        return;
    }
    // Nothing to simulate, but the step is made: the planes are where they were moved to, and not on their way from where they
    // were when the particles come.
    if (particleCount == 0) {
        _planes.EndStep();
        return;
    }
    if (_constraints.Sort() && !_constraints.GetSorted().empty()) {
        Send(_constraintBuffer, _constraints.GetSorted());
    }
    const auto colorStarts{_constraints.GetColorStarts()};
    const auto moveCount{static_cast<uint32_t>(_fixedMoves.size())};
    if (moveCount > 0) {
        Send<FixedMove>(_fixedMoveBuffer, _fixedMoves);
    }
    _planes.BeginStep(deltaSeconds);
    _uploadPlanes();

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PositionBinding, _positionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VelocityBinding, _velocityBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, CorrectionBinding, _correctionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ConstraintBinding, _constraintBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FixedMoveBinding, _fixedMoveBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PlaneBinding, _planeBuffer);

    // What is the same in every substep.
    const auto substepSeconds{deltaSeconds / static_cast<float>(_settings.Substeps)};
    const auto gravity{glm::length(_settings.Gravity)};
    _anchorShader.UseProgram();
    _anchorShader.SetUniformUint("MoveCount", moveCount);
    _integrateShader.UseProgram();
    _integrateShader.SetUniformUint("ParticleCount", particleCount);
    _integrateShader.SetUniformVec3("Gravity", _settings.Gravity);
    _integrateShader.SetUniformFloat("SubstepSeconds", substepSeconds);
    _constraintShader.UseProgram();
    _constraintShader.SetUniformFloat("InverseSubstepSquared", 1.f / (substepSeconds * substepSeconds));
    _constraintShader.SetUniformFloat("SamePlaceDistance", ParticleSolver::SamePlaceDistance);
    _velocityShader.UseProgram();
    _velocityShader.SetUniformUint("ParticleCount", particleCount);
    _velocityShader.SetUniformUint("PlaneCount", static_cast<uint32_t>(_planes.Get().size()));
    _velocityShader.SetUniformFloat("SubstepSeconds", substepSeconds);
    _velocityShader.SetUniformFloat("Allowance", ParticleSolver::LeavingSubsteps * gravity * substepSeconds * substepSeconds);
    _velocityShader.SetUniformFloat("RestingSpeed", ParticleSolver::RestingSubsteps * gravity * substepSeconds);
    _velocityShader.SetUniformFloat("Restitution", _settings.Restitution);

    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        if (moveCount > 0) {
            _anchorShader.UseProgram();
            _anchorShader.SetUniformFloat("Progress", progress);
            _dispatch(moveCount);
        }
        if (_planes.Advance(progress)) {
            _uploadPlanes();
        }

        _integrateShader.UseProgram();
        _dispatch(particleCount);

        _constraintShader.UseProgram();
        for (uint32_t color{0}; color < ColoredConstraints::SerialColor; ++color) {
            if (const auto count{colorStarts[color + 1] - colorStarts[color]}; count > 0) {
                _constraintShader.SetUniformUint("FirstConstraint", colorStarts[color]);
                _constraintShader.SetUniformUint("ConstraintCount", count);
                _dispatch(count);
            }
        }
        // The ones of the serial color share particles: one after the other.
        for (auto constraint{colorStarts[ColoredConstraints::SerialColor]}; constraint < colorStarts[ColoredConstraints::SerialColor + 1]; ++constraint) {
            _constraintShader.SetUniformUint("FirstConstraint", constraint);
            _constraintShader.SetUniformUint("ConstraintCount", 1);
            _dispatch(1);
        }

        _velocityShader.UseProgram();
        _dispatch(particleCount);
    }
    // What is read back, or sent, after the step sees what it wrote.
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);

    _planes.EndStep();
    // The fixed particles that moved are where they had to go: the mirror knows it without reading them back.
    for (const auto& move : _fixedMoves) {
        _positions[move.Particle] = move.Target;
    }
    _fixedMoves.clear();
    _arePositionsStale = true;
}
