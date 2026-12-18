#include "GpuParticleBuffers.h"

#include "Physics/Gpu/GpuParticleShaders.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <utility>

namespace {

using VE::Bindings::ParticleCorrectionBinding;
using VE::Bindings::ParticleLinkBinding;
using VE::Bindings::ParticlePositionBinding;
using VE::Bindings::ParticleVelocityBinding;
using VE::GpuParticle::LinksPerParticle;
using VE::GpuParticle::NoParticle;
using VE::GpuParticle::SearchesBit;

static_assert(sizeof(glm::vec4) == 16);

// Sends the elements of a buffer of the particles from first on.
void SendParticles(const GlBuffer& buffer, const uint32_t first, const std::span<const glm::vec4> elements) {
    glNamedBufferSubData(buffer.GetId(), static_cast<GLintptr>(first * sizeof(glm::vec4)), static_cast<GLsizeiptr>(elements.size_bytes()), elements.data());
}

// A buffer of newBytes with the oldBytes of buffer, and the rest cleared to zeros.
GlBuffer Grown(const GlBuffer& buffer, const GLsizeiptr oldBytes, const GLsizeiptr newBytes, const GLenum format, const GLenum dataFormat,
               const GLenum dataType) {
    auto grown{GlBuffer::Create()};
    glNamedBufferStorage(grown.GetId(), newBytes, nullptr, GL_DYNAMIC_STORAGE_BIT);
    if (oldBytes > 0) {
        glCopyNamedBufferSubData(buffer.GetId(), grown.GetId(), 0, 0, oldBytes);
    }
    glClearNamedBufferSubData(grown.GetId(), format, oldBytes, newBytes - oldBytes, dataFormat, dataType, nullptr);
    return grown;
}

}

void GpuParticleBuffers::Grow(const uint32_t capacity) {
    const auto oldBytes{static_cast<GLsizeiptr>(_positions.size() * sizeof(glm::vec4))};
    const auto newBytes{static_cast<GLsizeiptr>(capacity * sizeof(glm::vec4))};
    // Zeros: still, fixed particles that do not collide.
    for (auto* const buffer : {&_positionBuffer, &_previousPositionBuffer, &_velocityBuffer, &_correctionBuffer}) {
        *buffer = Grown(*buffer, oldBytes, newBytes, GL_RGBA32F, GL_RGBA, GL_FLOAT);
    }
    // Zeros, which nothing reads of a particle that does not collide.
    _linkBuffer = Grown(_linkBuffer, static_cast<GLsizeiptr>(_positions.size() * LinksPerParticle * sizeof(uint32_t)),
                        static_cast<GLsizeiptr>(capacity * LinksPerParticle * sizeof(uint32_t)), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT);
    // Written from scratch in every substep: nothing to keep.
    _nextPositionBuffer = GlBuffer::Create();
    glNamedBufferStorage(_nextPositionBuffer.GetId(), newBytes, nullptr, 0);
    _positions.resize(capacity, glm::vec3{0.f});
    _previousPositions.resize(capacity, glm::vec3{0.f});
    _inverseMasses.resize(capacity, 0.f);
    _radii.resize(capacity, 0.f);
    _groups.resize(capacity, 0);
    _selfDistances.resize(capacity, 0.f);
}

void GpuParticleBuffers::Add(const ParticleRange particles, const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses,
                             const float radius, const uint32_t group, const float selfDistance) {
    for (uint32_t i{0}; i < particles.Count; ++i) {
        assert(inverseMasses[i] >= 0.f);
        _positions[particles.First + i] = positions[i];
        _inverseMasses[particles.First + i] = inverseMasses[i];
        _radii[particles.First + i] = radius;
        _groups[particles.First + i] = group;
        _selfDistances[particles.First + i] = selfDistance;
    }
    _upload(particles);
}

void GpuParticleBuffers::Remove(const ParticleRange particles) {
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _inverseMasses[i] = 0.f;
        _radii[i] = 0.f;
        _groups[i] = 0;
        _selfDistances[i] = 0.f;
    }
    _upload(particles);
}

void GpuParticleBuffers::Bind() const {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ParticlePositionBinding, _positionBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ParticleVelocityBinding, _velocityBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ParticleCorrectionBinding, _correctionBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ParticleLinkBinding, _linkBuffer.GetId());
}

#pragma region Moving

void GpuParticleBuffers::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    if (_inverseMasses[particle] > 0.f) {
        const glm::vec4 velocityAndRadius{velocity, _radii[particle]};
        SendParticles(_velocityBuffer, particle, {&velocityAndRadius, 1});
    }
}

void GpuParticleBuffers::SetFixedPosition(const uint32_t particle, const glm::vec3 position) {
    assert(_inverseMasses[particle] == 0.f);
    _positions[particle] = position;
}

void GpuParticleBuffers::KeepPreviousPositions() {
    glCopyNamedBufferSubData(_positionBuffer.GetId(), _previousPositionBuffer.GetId(), 0, 0, static_cast<GLsizeiptr>(_positions.size() * sizeof(glm::vec4)));
    _arePreviousPositionsStale = true;
}

void GpuParticleBuffers::MarkMoved() {
    _arePositionsStale = true;
}

void GpuParticleBuffers::SwapPositions() {
    std::swap(_positionBuffer, _nextPositionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ParticlePositionBinding, _positionBuffer.GetId());
}

void GpuParticleBuffers::Translate(const glm::vec3 offset) {
    if (_positions.empty()) {
        return;
    }
    // On the CPU, so that it sums as the CPU solver does. Only when the origin changes.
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

#pragma endregion

#pragma region Reading back

std::span<const glm::vec3> GpuParticleBuffers::ReadPositions() {
    if (_arePositionsStale) {
        _transfer.resize(_positions.size());
        glGetNamedBufferSubData(_positionBuffer.GetId(), 0, static_cast<GLsizeiptr>(_transfer.size() * sizeof(glm::vec4)), _transfer.data());
        std::ranges::transform(_transfer, _positions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePositionsStale = false;
        ++_readCount;
    }
    return _positions;
}

std::span<const glm::vec3> GpuParticleBuffers::ReadPreviousPositions() {
    if (_arePreviousPositionsStale) {
        _transfer.resize(_previousPositions.size());
        glGetNamedBufferSubData(_previousPositionBuffer.GetId(), 0, static_cast<GLsizeiptr>(_transfer.size() * sizeof(glm::vec4)), _transfer.data());
        std::ranges::transform(_transfer, _previousPositions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePreviousPositionsStale = false;
        ++_readCount;
    }
    return _previousPositions;
}

std::vector<glm::vec3> GpuParticleBuffers::ReadVelocities() const {
    std::vector<glm::vec4> velocitiesAndRadii(_positions.size());
    if (!velocitiesAndRadii.empty()) {
        glGetNamedBufferSubData(_velocityBuffer.GetId(), 0, static_cast<GLsizeiptr>(velocitiesAndRadii.size() * sizeof(glm::vec4)), velocitiesAndRadii.data());
    }
    std::vector<glm::vec3> velocities(velocitiesAndRadii.size());
    std::ranges::transform(velocitiesAndRadii, velocities.begin(), [](const glm::vec4 velocityAndRadius) { return glm::vec3{velocityAndRadius}; });
    return velocities;
}

std::vector<uint32_t> GpuParticleBuffers::ReadLinks() const {
    std::vector<uint32_t> links(_positions.size() * LinksPerParticle);
    if (!links.empty()) {
        glGetNamedBufferSubData(_linkBuffer.GetId(), 0, static_cast<GLsizeiptr>(links.size() * sizeof(uint32_t)), links.data());
    }
    return links;
}

#pragma endregion

#pragma region Getters

std::size_t GpuParticleBuffers::GetCount() const {
    return _positions.size();
}

std::span<const glm::vec3> GpuParticleBuffers::GetKnownPositions() const {
    return _positions;
}

std::span<const float> GpuParticleBuffers::GetInverseMasses() const {
    return _inverseMasses;
}

std::span<const float> GpuParticleBuffers::GetRadii() const {
    return _radii;
}

std::span<const uint32_t> GpuParticleBuffers::GetGroups() const {
    return _groups;
}

std::span<const float> GpuParticleBuffers::GetSelfDistances() const {
    return _selfDistances;
}

uint32_t GpuParticleBuffers::GetPositionBuffer() const {
    return _positionBuffer.GetId();
}

uint32_t GpuParticleBuffers::GetPreviousPositionBuffer() const {
    return _previousPositionBuffer.GetId();
}

uint32_t GpuParticleBuffers::GetVelocityBuffer() const {
    return _velocityBuffer.GetId();
}

uint32_t GpuParticleBuffers::GetNextPositionBuffer() const {
    return _nextPositionBuffer.GetId();
}

uint32_t GpuParticleBuffers::GetReadCount() const {
    return _readCount;
}

#pragma endregion

void GpuParticleBuffers::_upload(const ParticleRange particles) {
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
    // Their group, rest position and SelfDistance, and nothing of who had these places before. The ones kept out of their
    // object always look.
    _linkTransfer.clear();
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _linkTransfer.append_range(std::array{_groups[i] | (_selfDistances[i] > 0.f ? SearchesBit : 0u), NoParticle, 0u, 0u,
                                              std::bit_cast<uint32_t>(_positions[i].x), std::bit_cast<uint32_t>(_positions[i].y),
                                              std::bit_cast<uint32_t>(_positions[i].z), std::bit_cast<uint32_t>(_selfDistances[i])});
    }
    glNamedBufferSubData(_linkBuffer.GetId(), static_cast<GLintptr>(particles.First * LinksPerParticle * sizeof(uint32_t)),
                         static_cast<GLsizeiptr>(_linkTransfer.size() * sizeof(uint32_t)), _linkTransfer.data());
}
