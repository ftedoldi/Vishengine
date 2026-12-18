#include "GpuParticleBuffers.h"

#include "Physics/Gpu/GpuParticleShaders.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Shaders/GlslShaders/Bindings.h"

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
void SendParticles(const GpuBuffer& buffer, const uint32_t first, const std::span<const glm::vec4> elements) {
    buffer.Update(first, elements);
}

// A buffer of newBytes with the oldBytes of buffer, and the rest cleared to zeros.
GpuBuffer Grown(GpuDevice& device, const GpuBuffer& buffer, const std::size_t oldBytes, const std::size_t newBytes) {
    GpuBuffer grown{device, GpuBufferUsage::Storage, newBytes};
    auto& commands{device.GetCommands()};
    if (oldBytes > 0) {
        commands.Copy(buffer, 0, grown, 0, oldBytes);
    }
    commands.Clear(grown, oldBytes, newBytes - oldBytes, std::array{0u});
    return grown;
}

}

GpuParticleBuffers::GpuParticleBuffers(GpuDevice& device)
    : _device{device},
      _positionBuffer{device, GpuBufferUsage::Storage},
      _previousPositionBuffer{device, GpuBufferUsage::Storage},
      _velocityBuffer{device, GpuBufferUsage::Storage},
      _correctionBuffer{device, GpuBufferUsage::Storage},
      _nextPositionBuffer{device, GpuBufferUsage::Storage},
      _linkBuffer{device, GpuBufferUsage::Storage} {}

void GpuParticleBuffers::Grow(const uint32_t capacity) {
    const auto oldBytes{_positions.size() * sizeof(glm::vec4)};
    const auto newBytes{capacity * sizeof(glm::vec4)};
    // Zeros: still, fixed particles that do not collide.
    for (auto* const buffer : {&_positionBuffer, &_previousPositionBuffer, &_velocityBuffer, &_correctionBuffer}) {
        *buffer = Grown(_device, *buffer, oldBytes, newBytes);
    }
    // Zeros, which nothing reads of a particle that does not collide.
    _linkBuffer = Grown(_device, _linkBuffer, _positions.size() * LinksPerParticle * sizeof(uint32_t), capacity * LinksPerParticle * sizeof(uint32_t));
    // Written from scratch in every substep: nothing to keep.
    _nextPositionBuffer = GpuBuffer{_device, GpuBufferUsage::Storage, newBytes};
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
    auto& commands{_device.GetCommands()};
    commands.BindStorageBuffer(ParticlePositionBinding, _positionBuffer);
    commands.BindStorageBuffer(ParticleVelocityBinding, _velocityBuffer);
    commands.BindStorageBuffer(ParticleCorrectionBinding, _correctionBuffer);
    commands.BindStorageBuffer(ParticleLinkBinding, _linkBuffer);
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
    _device.GetCommands().Copy(_positionBuffer, 0, _previousPositionBuffer, 0, _positions.size() * sizeof(glm::vec4));
    _arePreviousPositionsStale = true;
}

void GpuParticleBuffers::MarkMoved() {
    _arePositionsStale = true;
}

void GpuParticleBuffers::SwapPositions() {
    std::swap(_positionBuffer, _nextPositionBuffer);
    _device.GetCommands().BindStorageBuffer(ParticlePositionBinding, _positionBuffer);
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
        _device.GetCommands().Read(_positionBuffer, 0, std::as_writable_bytes(std::span{_transfer}));
        std::ranges::transform(_transfer, _positions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePositionsStale = false;
        ++_readCount;
    }
    return _positions;
}

std::span<const glm::vec3> GpuParticleBuffers::ReadPreviousPositions() {
    if (_arePreviousPositionsStale) {
        _transfer.resize(_previousPositions.size());
        _device.GetCommands().Read(_previousPositionBuffer, 0, std::as_writable_bytes(std::span{_transfer}));
        std::ranges::transform(_transfer, _previousPositions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePreviousPositionsStale = false;
        ++_readCount;
    }
    return _previousPositions;
}

std::vector<glm::vec3> GpuParticleBuffers::ReadVelocities() const {
    std::vector<glm::vec4> velocitiesAndRadii(_positions.size());
    if (!velocitiesAndRadii.empty()) {
        _device.GetCommands().Read(_velocityBuffer, 0, std::as_writable_bytes(std::span{velocitiesAndRadii}));
    }
    std::vector<glm::vec3> velocities(velocitiesAndRadii.size());
    std::ranges::transform(velocitiesAndRadii, velocities.begin(), [](const glm::vec4 velocityAndRadius) { return glm::vec3{velocityAndRadius}; });
    return velocities;
}

std::vector<uint32_t> GpuParticleBuffers::ReadLinks() const {
    std::vector<uint32_t> links(_positions.size() * LinksPerParticle);
    if (!links.empty()) {
        _device.GetCommands().Read(_linkBuffer, 0, std::as_writable_bytes(std::span{links}));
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

const GpuBuffer& GpuParticleBuffers::GetPositionBuffer() const {
    return _positionBuffer;
}

const GpuBuffer& GpuParticleBuffers::GetPreviousPositionBuffer() const {
    return _previousPositionBuffer;
}

const GpuBuffer& GpuParticleBuffers::GetVelocityBuffer() const {
    return _velocityBuffer;
}

const GpuBuffer& GpuParticleBuffers::GetNextPositionBuffer() const {
    return _nextPositionBuffer;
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
    _linkBuffer.Update(particles.First * LinksPerParticle, std::span<const uint32_t>{_linkTransfer});
}
