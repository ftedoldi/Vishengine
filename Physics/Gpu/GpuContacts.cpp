#include "GpuContacts.h"

#include "Physics/Gpu/GpuParticleBuffers.h"
#include "Physics/Gpu/GpuParticleShaders.h"
#include "Physics/Particles/ParticleConstants.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <bit>
#include <utility>

namespace {

using VE::GpuParticle::Dispatch;
using VE::GpuParticle::LinksPerParticle;
using VE::GpuParticle::NoParticle;
using VE::GpuParticle::SearchesBit;

// In meters, and in radii of the largest particle. See Docs/Physics.md.
constexpr float MinRegionSize{1.f};
constexpr float RegionSizeInRadii{2.f};

// Of a MovedParticle of the shaders of the contacts (ParticleMoved.glsl): four vec4, and the 16 particles it touched.
constexpr GLsizeiptr MovedParticleBytes{4 * 16 + 16 * 4};

// Few cells share a slot.
constexpr uint32_t SlotsPerParticle{2};
constexpr uint32_t MinSlotCount{64};

// The blocks PushConstants of ParticleRegions.glsl and ParticlePairs.glsl (std140).
struct RegionConstants {
    // 1 in the first run, 0 in the second.
    uint32_t IsMarking{};
};

struct ContactConstants {
    uint32_t ReadCrowding{};
};

}

GpuContacts::GpuContacts(const std::filesystem::path& shadersDirectory)
    : _regionShader{shadersDirectory / "ParticleRegions.glsl"},
      _gridShader{shadersDirectory / "ParticleGrid.glsl"},
      _contactShader{shadersDirectory / "ParticleContacts.glsl"},
      _contactVelocityShader{shadersDirectory / "ParticleContactVelocities.glsl"} {
    static_assert(VE::Particle::NextToEachOther == 1.001f, "as in ParticlePairs.glsl");
    static_assert(VE::Particle::SelfTravelShare == 0.2f, "as in ParticleCells.glsl");
}

#pragma region Objects

void GpuContacts::Grow(const uint32_t capacity) {
    // Written from scratch in every substep: nothing to keep.
    _slotCount = std::max(std::bit_ceil(capacity * SlotsPerParticle), MinSlotCount);
    for (const auto& [buffer, bytes] : {std::pair{&_movedBuffer, static_cast<GLsizeiptr>(capacity) * MovedParticleBytes},
                                       std::pair{&_headBuffer, static_cast<GLsizeiptr>(_slotCount * sizeof(uint32_t))},
                                       std::pair{&_regionBuffer, static_cast<GLsizeiptr>(_slotCount * 2 * sizeof(uint32_t))}}) {
        *buffer = GlBuffer::Create();
        glNamedBufferStorage(buffer->GetId(), bytes, nullptr, 0);
    }
}

void GpuContacts::OnAdded(const ParticleCollision collision, const uint32_t count) {
    if (collision.Radius > 0.f) {
        _looseCollidingCount += collision.WithEachOther ? count : 0;
        _collidingObjectCount += collision.WithEachOther ? 0 : 1;
        _largestRadius = std::max(_largestRadius, collision.Radius);
    }
    if (collision.SelfDistance > 0.f) {
        ++_selfObjectCount;
        _largestSelfDistance = std::max(_largestSelfDistance, collision.SelfDistance);
    }
}

void GpuContacts::OnRemoved(const ParticleCollision collision, const uint32_t count) {
    if (collision.Radius > 0.f) {
        _looseCollidingCount -= collision.WithEachOther ? count : 0;
        _collidingObjectCount -= collision.WithEachOther ? 0 : 1;
        // An assigned number, never a computed one.
        _areLargestSizesStale = _areLargestSizesStale || collision.Radius == _largestRadius;
    }
    if (collision.SelfDistance > 0.f) {
        --_selfObjectCount;
        _areLargestSizesStale = _areLargestSizesStale || collision.SelfDistance == _largestSelfDistance;
    }
}

bool GpuContacts::CanParticlesTouch() const {
    return _looseCollidingCount + _collidingObjectCount >= 2 || _selfObjectCount > 0;
}

#pragma endregion

#pragma region Steps

ContactStepSizes GpuContacts::PrepareStep(const std::span<const float> radii, const std::span<const float> selfDistances) {
    if (_areLargestSizesStale) {
        // 0 for the free places.
        _largestRadius = radii.empty() ? 0.f : std::ranges::max(radii);
        _largestSelfDistance = selfDistances.empty() ? 0.f : std::ranges::max(selfDistances);
        _areLargestSizesStale = false;
    }
    // As large as the furthest that two particles touch: the ones touching a particle are in its cell or around it.
    return {.InverseCellSize = 1.f / std::max(2.f * _largestRadius, _largestSelfDistance),
            .SlotMask = _slotCount - 1,
            .LargestRadius = _largestRadius,
            .InverseRegionSize = 1.f / std::max(MinRegionSize, RegionSizeInRadii * _largestRadius)};
}

void GpuContacts::Bind() const {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VE::Bindings::ParticleHeadBinding, _headBuffer.GetId());
}

uint32_t GpuContacts::FindSearchingParticles(const uint32_t particleCount) {
    // The particles that collide with everything always look: only the ones of the objects are to be told apart.
    if (_collidingObjectCount == 0) {
        return 0;
    }
    // No group marked any region: the smallest is the largest number, the largest is 0.
    constexpr std::array<uint32_t, 2> unmarked{0xFFFFFFFF, 0};
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glClearNamedBufferData(_regionBuffer.GetId(), GL_RG32UI, GL_RG_INTEGER, GL_UNSIGNED_INT, unmarked.data());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VE::Bindings::ParticleRegionBinding, _regionBuffer.GetId());
    _regionShader.UseProgram();
    for (const auto isMarking : {true, false}) {
        _regionShader.SetPushConstants(RegionConstants{.IsMarking = isMarking ? 1u : 0u});
        Dispatch(particleCount);
    }
    return 2;
}

uint32_t GpuContacts::Solve(GpuParticleBuffers& particles) {
    const auto particleCount{static_cast<uint32_t>(particles.GetCount())};
    // The grid, from scratch: the particles are not where they were in the substep before.
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glClearNamedBufferData(_headBuffer.GetId(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &NoParticle);
    _gridShader.UseProgram();
    Dispatch(particleCount);

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VE::Bindings::ParticleMovedBinding, _movedBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VE::Bindings::ParticleContactPositionBinding, particles.GetNextPositionBuffer());
    _contactShader.UseProgram();
    _contactShader.SetPushConstants(ContactConstants{.ReadCrowding = _readCrowding});
    Dispatch(particleCount);
    _contactVelocityShader.UseProgram();
    _contactVelocityShader.SetPushConstants(ContactConstants{.ReadCrowding = _readCrowding});
    Dispatch(particleCount);

    // The written positions are read, and the crowding of this substep is read in the next.
    particles.SwapPositions();
    _readCrowding = 1 - _readCrowding;
    return 3;
}

uint32_t GpuContacts::ReadSearchedParticleCount(const GpuParticleBuffers& particles) const {
    if (!CanParticlesTouch()) {
        return 0;
    }
    const auto links{particles.ReadLinks()};
    const auto groups{particles.GetGroups()};
    const auto radii{particles.GetRadii()};
    const auto selfDistances{particles.GetSelfDistances()};
    uint32_t count{0};
    for (auto particle{0uz}; particle < particles.GetCount(); ++particle) {
        const auto isSearched{groups[particle] == 0 || (links[particle * LinksPerParticle] & SearchesBit) != 0};
        count += (radii[particle] > 0.f || selfDistances[particle] > 0.f) && isSearched ? 1 : 0;
    }
    return count;
}

#pragma endregion
