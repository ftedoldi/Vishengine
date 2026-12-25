#include "GpuParticleBuffers.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Particles/GpuParticleConstants.h"

#include <glm/vec4.hpp>

#include <algorithm>
#include <cassert>
#include <utility>

namespace {

using VE::GpuParticle::ContactDataSize;

static_assert(sizeof(glm::vec4) == 16);

// Keeps what the buffer held: the rest is zeros.
void GrowWithZeros(GpuDevice& device, GpuBuffer& buffer, const std::size_t bytes) {
    const std::size_t oldBytes{buffer.GetBytes()};
    buffer.Grow(bytes);
    device.GetCommands().Clear(buffer, oldBytes, buffer.GetBytes() - oldBytes, 0);
}

// The first elements of a buffer.
template<typename Element>
std::vector<Element> ReadElements(const GpuBuffer& buffer, const std::size_t count) {
    std::vector<Element> elements(count);
    if (count > 0) {
        buffer.Read(0, elements);
    }
    return elements;
}

}

GpuParticleBuffers::GpuParticleBuffers(GpuDevice& device)
    : _device{device},
      _positionBuffer{device, GpuBufferUsage::Storage},
      _previousPositionBuffer{device, GpuBufferUsage::Storage},
      _velocityBuffer{device, GpuBufferUsage::Storage},
      _correctionBuffer{device, GpuBufferUsage::Storage},
      _nextPositionBuffer{device, GpuBufferUsage::Storage},
      _contactDataBuffer{device, GpuBufferUsage::Storage} {}

#pragma region Particles

void GpuParticleBuffers::Grow(const uint32_t capacity) {
    // Zeros: still, fixed particles that do not collide.
    for (GpuBuffer* const buffer : {&_positionBuffer, &_previousPositionBuffer, &_velocityBuffer, &_correctionBuffer}) {
        GrowWithZeros(_device, *buffer, capacity * sizeof(glm::vec4));
    }
    GrowWithZeros(_device, _contactDataBuffer, capacity * ContactDataSize * sizeof(uint32_t));
    // Written from scratch in every substep: nothing to keep.
    _nextPositionBuffer.Reallocate(capacity * sizeof(glm::vec4));
    _mirror.Grow(capacity);
}

void GpuParticleBuffers::Add(const ParticleRange particles, const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses,
                             const ParticleCollision collision, const uint32_t group) {
    _mirror.Add(particles, positions, inverseMasses, collision, group);
    _upload(particles);
}

void GpuParticleBuffers::Remove(const ParticleRange particles) {
    _mirror.Remove(particles);
    _upload(particles);
}

void GpuParticleBuffers::Bind() const {
    auto& commands{_device.GetCommands()};
    commands.BindStorageBuffer(VE::Bindings::ParticlePositionBinding, _positionBuffer);
    commands.BindStorageBuffer(VE::Bindings::ParticleVelocityBinding, _velocityBuffer);
    commands.BindStorageBuffer(VE::Bindings::ParticleCorrectionBinding, _correctionBuffer);
    commands.BindStorageBuffer(VE::Bindings::ParticleContactDataBinding, _contactDataBuffer);
}

#pragma endregion

#pragma region Moving

void GpuParticleBuffers::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    if (_mirror.GetInverseMasses()[particle] > 0.f) {
        const glm::vec4 velocityAndRadius{velocity, _mirror.GetRadii()[particle]};
        _velocityBuffer.Update(particle, std::span{&velocityAndRadius, 1});
    }
}

void GpuParticleBuffers::SetFixedPosition(const uint32_t particle, const glm::vec3 position) {
    assert(_mirror.GetInverseMasses()[particle] == 0.f);
    _mirror.SetPosition(particle, position);
}

void GpuParticleBuffers::KeepPreviousPositions() {
    _device.GetCommands().Copy(_positionBuffer, 0, _previousPositionBuffer, 0, GetCount() * sizeof(glm::vec4));
    _arePreviousPositionsStale = true;
}

void GpuParticleBuffers::MarkMoved() {
    _arePositionsStale = true;
}

void GpuParticleBuffers::SwapPositions() {
    std::swap(_positionBuffer, _nextPositionBuffer);
    _device.GetCommands().BindStorageBuffer(VE::Bindings::ParticlePositionBinding, _positionBuffer);
}

void GpuParticleBuffers::Translate(const glm::vec3 offset) {
    if (GetCount() == 0) {
        return;
    }
    // On the CPU, so that it sums as the CPU solver does. Only when the origin changes.
    static_cast<void>(ReadPositions());
    static_cast<void>(ReadPreviousPositions());
    _mirror.Translate(offset);
    const ParticleRange all{.First = 0, .Count = static_cast<uint32_t>(GetCount())};
    _positionBuffer.Update(0, _mirror.PackPositions(all));
    _previousPositionBuffer.Update(0, _mirror.PackPreviousPositions(all));
}

#pragma endregion

#pragma region Reading back

std::span<const glm::vec3> GpuParticleBuffers::ReadPositions() {
    if (std::exchange(_arePositionsStale, false)) {
        _mirror.SetPositions(ReadElements<glm::vec4>(_positionBuffer, GetCount()));
        ++_readCount;
    }
    return _mirror.GetPositions();
}

std::span<const glm::vec3> GpuParticleBuffers::ReadPreviousPositions() {
    if (std::exchange(_arePreviousPositionsStale, false)) {
        _mirror.SetPreviousPositions(ReadElements<glm::vec4>(_previousPositionBuffer, GetCount()));
        ++_readCount;
    }
    return _mirror.GetPreviousPositions();
}

std::vector<glm::vec3> GpuParticleBuffers::ReadVelocities() const {
    const auto velocitiesAndRadii{ReadElements<glm::vec4>(_velocityBuffer, GetCount())};
    std::vector<glm::vec3> velocities(velocitiesAndRadii.size());
    std::ranges::transform(velocitiesAndRadii, velocities.begin(), [](const glm::vec4 velocityAndRadius) { return glm::vec3{velocityAndRadius}; });
    return velocities;
}

std::vector<uint32_t> GpuParticleBuffers::ReadContactData() const {
    return ReadElements<uint32_t>(_contactDataBuffer, GetCount() * ContactDataSize);
}

uint32_t GpuParticleBuffers::GetReadCount() const {
    return _readCount;
}

#pragma endregion

#pragma region Getters

std::size_t GpuParticleBuffers::GetCount() const {
    return _mirror.GetCount();
}

const GpuParticleMirror& GpuParticleBuffers::GetMirror() const {
    return _mirror;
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

#pragma endregion

void GpuParticleBuffers::_upload(const ParticleRange particles) {
    const auto positions{_mirror.PackPositions(particles)};
    _positionBuffer.Update(particles.First, positions);
    // Nothing before: what is drawn between the two is where they are.
    _previousPositionBuffer.Update(particles.First, positions);
    _velocityBuffer.Update(particles.First, _mirror.PackStillVelocities(particles));
    _contactDataBuffer.Update(static_cast<std::size_t>(particles.First) * ContactDataSize, _mirror.PackContactData(particles));
}
