#include "GpuParticleMirror.h"

#include "Shaders/GlslShaders/Particles/GpuParticleConstants.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>

namespace {

using VE::GpuParticle::LinkGroup;
using VE::GpuParticle::LinkNext;
using VE::GpuParticle::LinkRest;
using VE::GpuParticle::LinkSelfDistance;
using VE::GpuParticle::LinksPerParticle;
using VE::GpuParticle::NoParticle;
using VE::GpuParticle::SearchesBit;

// Points with a number each, for the particles of a range.
std::vector<glm::vec4> Pack(const std::span<const glm::vec3> points, const std::span<const float> numbers, const ParticleRange particles) {
    std::vector<glm::vec4> packed(particles.Count);
    std::ranges::transform(points.subspan(particles.First, particles.Count), numbers.subspan(particles.First, particles.Count), packed.begin(),
                           [](const glm::vec3 point, const float number) { return glm::vec4{point, number}; });
    return packed;
}

void Unpack(const std::span<const glm::vec4> packed, std::vector<glm::vec3>& points) {
    assert(packed.size() == points.size());
    std::ranges::transform(packed, points.begin(), [](const glm::vec4 pointAndNumber) { return glm::vec3{pointAndNumber}; });
}

}

#pragma region Particles

void GpuParticleMirror::Grow(const uint32_t capacity) {
    _positions.resize(capacity, glm::vec3{0.f});
    _previousPositions.resize(capacity, glm::vec3{0.f});
    _inverseMasses.resize(capacity, 0.f);
    _radii.resize(capacity, 0.f);
    _groups.resize(capacity, 0);
    _selfDistances.resize(capacity, 0.f);
}

void GpuParticleMirror::Add(const ParticleRange particles, const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses,
                            const ParticleCollision collision, const uint32_t group) {
    assert(positions.size() == particles.Count && inverseMasses.size() == particles.Count);
    for (uint32_t i{0}; i < particles.Count; ++i) {
        const uint32_t particle{particles.First + i};
        assert(inverseMasses[i] >= 0.f);
        _positions[particle] = positions[i];
        _previousPositions[particle] = positions[i];
        _inverseMasses[particle] = inverseMasses[i];
        _radii[particle] = collision.Radius;
        _groups[particle] = group;
        _selfDistances[particle] = collision.SelfDistance;
    }
}

void GpuParticleMirror::Remove(const ParticleRange particles) {
    for (uint32_t particle{particles.First}; particle < particles.First + particles.Count; ++particle) {
        _previousPositions[particle] = _positions[particle];
        _inverseMasses[particle] = 0.f;
        _radii[particle] = 0.f;
        _groups[particle] = 0;
        _selfDistances[particle] = 0.f;
    }
}

#pragma endregion

#pragma region Moving

void GpuParticleMirror::SetPosition(const uint32_t particle, const glm::vec3 position) {
    _positions[particle] = position;
}

void GpuParticleMirror::SetPositions(const std::span<const glm::vec4> positions) {
    Unpack(positions, _positions);
}

void GpuParticleMirror::SetPreviousPositions(const std::span<const glm::vec4> positions) {
    Unpack(positions, _previousPositions);
}

void GpuParticleMirror::Translate(const glm::vec3 offset) {
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _positions[i] += offset;
        _previousPositions[i] += offset;
    }
}

#pragma endregion

#pragma region Packing

std::vector<glm::vec4> GpuParticleMirror::PackPositions(const ParticleRange particles) const {
    return Pack(_positions, _inverseMasses, particles);
}

std::vector<glm::vec4> GpuParticleMirror::PackPreviousPositions(const ParticleRange particles) const {
    return Pack(_previousPositions, _inverseMasses, particles);
}

std::vector<glm::vec4> GpuParticleMirror::PackStillVelocities(const ParticleRange particles) const {
    std::vector<glm::vec4> packed(particles.Count);
    std::ranges::transform(GetRadii().subspan(particles.First, particles.Count), packed.begin(), [](const float radius) { return glm::vec4{0.f, 0.f, 0.f, radius}; });
    return packed;
}

std::vector<uint32_t> GpuParticleMirror::PackLinks(const ParticleRange particles) const {
    std::vector<uint32_t> links{};
    links.reserve(static_cast<std::size_t>(particles.Count) * LinksPerParticle);
    for (uint32_t i{particles.First}; i < particles.First + particles.Count; ++i) {
        std::array<uint32_t, LinksPerParticle> own{};
        // The particles that are kept out of their own object always look for others.
        own[LinkGroup] = _groups[i] | (_selfDistances[i] > 0.f ? SearchesBit : 0u);
        own[LinkNext] = NoParticle;
        own[LinkRest] = std::bit_cast<uint32_t>(_positions[i].x);
        own[LinkRest + 1] = std::bit_cast<uint32_t>(_positions[i].y);
        own[LinkRest + 2] = std::bit_cast<uint32_t>(_positions[i].z);
        own[LinkSelfDistance] = std::bit_cast<uint32_t>(_selfDistances[i]);
        links.append_range(own);
    }
    return links;
}

#pragma endregion

#pragma region Getters

std::size_t GpuParticleMirror::GetCount() const {
    return _positions.size();
}

std::span<const glm::vec3> GpuParticleMirror::GetPositions() const {
    return _positions;
}

std::span<const glm::vec3> GpuParticleMirror::GetPreviousPositions() const {
    return _previousPositions;
}

std::span<const float> GpuParticleMirror::GetInverseMasses() const {
    return _inverseMasses;
}

std::span<const float> GpuParticleMirror::GetRadii() const {
    return _radii;
}

std::span<const uint32_t> GpuParticleMirror::GetGroups() const {
    return _groups;
}

std::span<const float> GpuParticleMirror::GetSelfDistances() const {
    return _selfDistances;
}

#pragma endregion
