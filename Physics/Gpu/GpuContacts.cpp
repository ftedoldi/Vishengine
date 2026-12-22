#include "GpuContacts.h"

#include "Physics/Gpu/GpuParticleBuffers.h"
#include "Physics/Gpu/GpuParticleShaders.h"
#include "Physics/Particles/ParticleConstants.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <algorithm>
#include <bit>
#include <utility>
#include <vector>

namespace {

using VE::GpuParticle::Dispatch;
using VE::GpuParticle::LinksPerParticle;
using VE::GpuParticle::NoParticle;
using VE::GpuParticle::SearchesBit;

// In meters, and in radii of the largest particle. See Docs/Physics.md.
constexpr float MinRegionSize{1.f};
constexpr float RegionSizeInRadii{2.f};

// Of a MovedParticle of the shaders of the contacts (ParticleMoved.glsl): four vec4, and the 16 particles it touched.
constexpr std::size_t MovedParticleBytes{4 * 16 + 16 * 4};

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

GpuContacts::GpuContacts(GpuDevice& device, const std::filesystem::path& spirvDirectory)
    : _device{device},
      _regionShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleRegions.spv")},
      _gridShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleGrid.spv")},
      _contactShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleContacts.spv")},
      _contactVelocityShader{GpuPipeline::Compute(device, spirvDirectory / "ParticleContactVelocities.spv")},
      _movedBuffer{device, GpuBufferUsage::Storage},
      _headBuffer{device, GpuBufferUsage::Storage},
      _regionBuffer{device, GpuBufferUsage::Storage},
      _unmarkedRegionBuffer{device, GpuBufferUsage::Storage} {
    static_assert(VE::Particle::NextToEachOther == 1.001f, "as in ParticlePairs.glsl");
    static_assert(VE::Particle::SelfTravelShare == 0.2f, "as in ParticleCells.glsl");
}

#pragma region Objects

void GpuContacts::Grow(const uint32_t capacity) {
    // Written from scratch in every substep: nothing to keep.
    _slotCount = std::max(std::bit_ceil(capacity * SlotsPerParticle), MinSlotCount);
    for (const auto& [buffer, bytes] : {std::pair{&_movedBuffer, static_cast<std::size_t>(capacity) * MovedParticleBytes},
                                       std::pair{&_headBuffer, static_cast<std::size_t>(_slotCount) * sizeof(uint32_t)},
                                       std::pair{&_regionBuffer, static_cast<std::size_t>(_slotCount) * 2 * sizeof(uint32_t)}}) {
        *buffer = GpuBuffer{_device, GpuBufferUsage::Storage, bytes};
    }
    // No group marked any region: the smallest is the largest number, the largest is 0.
    std::vector<uint32_t> unmarked(static_cast<std::size_t>(_slotCount) * 2, 0);
    for (auto region{0uz}; region < unmarked.size(); region += 2) {
        unmarked[region] = 0xFFFFFFFF;
    }
    _unmarkedRegionBuffer.SetData(unmarked);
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
    _device.GetCommands().BindStorageBuffer(VE::Bindings::ParticleHeadBinding, _headBuffer);
}

uint32_t GpuContacts::FindSearchingParticles(const uint32_t particleCount) {
    // The particles that collide with everything always look: only the ones of the objects are to be told apart.
    if (_collidingObjectCount == 0) {
        return 0;
    }
    auto& commands{_device.GetCommands()};
    commands.Copy(_unmarkedRegionBuffer, 0, _regionBuffer, 0, _regionBuffer.GetBytes());
    commands.BindStorageBuffer(VE::Bindings::ParticleRegionBinding, _regionBuffer);
    commands.Use(_regionShader);
    for (const auto isMarking : {true, false}) {
        commands.SetPushConstants(RegionConstants{.IsMarking = isMarking ? 1u : 0u});
        Dispatch(commands, particleCount);
    }
    return 2;
}

uint32_t GpuContacts::Solve(GpuParticleBuffers& particles) {
    const auto particleCount{static_cast<uint32_t>(particles.GetCount())};
    auto& commands{_device.GetCommands()};
    // The grid, from scratch: the particles are not where they were in the substep before.
    commands.Clear(_headBuffer, 0, _headBuffer.GetBytes(), NoParticle);
    commands.Use(_gridShader);
    Dispatch(commands, particleCount);

    commands.BindStorageBuffer(VE::Bindings::ParticleMovedBinding, _movedBuffer);
    commands.BindStorageBuffer(VE::Bindings::ParticleContactPositionBinding, particles.GetNextPositionBuffer());
    commands.Use(_contactShader);
    commands.SetPushConstants(ContactConstants{.ReadCrowding = _readCrowding});
    Dispatch(commands, particleCount);
    commands.Use(_contactVelocityShader);
    commands.SetPushConstants(ContactConstants{.ReadCrowding = _readCrowding});
    Dispatch(commands, particleCount);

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
