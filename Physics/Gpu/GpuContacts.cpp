#include "GpuContacts.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Particles/GpuParticleConstants.h"

#include <glm/vec4.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <vector>

namespace {

using VE::GpuParticle::GroupOffset;
using VE::GpuParticle::ContactDataSize;
using VE::GpuParticle::MaxListedTouches;
using VE::GpuParticle::NoParticle;
using VE::GpuParticle::CandidateBit;

// In meters, and in radii of the largest particle. See Docs/Physics.md.
constexpr float MinRegionSize{1.f};
constexpr float RegionSizeInRadii{2.f};

// Of a MovedParticle of the shaders of the contacts (ParticleMoved.glsl): four vec4, and the particles it touched.
constexpr std::size_t MovedParticleBytes{4 * sizeof(glm::vec4) + MaxListedTouches * sizeof(uint32_t)};
static_assert(MovedParticleBytes % sizeof(glm::vec4) == 0, "std430 rounds the struct up to a vec4");

// Few cells share a slot.
constexpr uint32_t SlotsPerParticle{2};
constexpr uint32_t MinSlotCount{64};

// The smallest and the largest group that marked a region (ParticleRegions.glsl): the opposite when none did.
struct RegionGroups {
    uint32_t Smallest{std::numeric_limits<uint32_t>::max()};
    uint32_t Largest{0};
};

// The blocks PushConstants of ParticleRegions.glsl and ParticlePairs.glsl (std140).
struct RegionConstants {
    // 1 in the first run, 0 in the second.
    uint32_t IsMarking{};
};

struct ContactConstants {
    uint32_t ReadDivisor{};
};

}

GpuContacts::GpuContacts(GpuDevice& device, const std::filesystem::path& spirvDirectory)
    : _device{device},
      _regionPipeline{GpuPipeline::Compute(device, spirvDirectory / "ParticleRegions.spv")},
      _gridPipeline{GpuPipeline::Compute(device, spirvDirectory / "ParticleGrid.spv")},
      _contactPipeline{GpuPipeline::Compute(device, spirvDirectory / "ParticleContacts.spv")},
      _contactVelocityPipeline{GpuPipeline::Compute(device, spirvDirectory / "ParticleContactVelocities.spv")},
      _movedBuffer{device, GpuBufferUsage::Storage},
      _headBuffer{device, GpuBufferUsage::Storage},
      _regionBuffer{device, GpuBufferUsage::Storage},
      _unmarkedRegionBuffer{device, GpuBufferUsage::Storage} {}

#pragma region Objects

void GpuContacts::Grow(const uint32_t capacity) {
    // Written from scratch in every substep: nothing to keep.
    _slotCount = std::max(std::bit_ceil(capacity * SlotsPerParticle), MinSlotCount);
    _movedBuffer.Reallocate(capacity * MovedParticleBytes);
    _headBuffer.Reallocate(_slotCount * sizeof(uint32_t));
    _regionBuffer.Reallocate(_slotCount * sizeof(RegionGroups));
    _unmarkedRegionBuffer.SetData(std::vector<RegionGroups>(_slotCount));
}

void GpuContacts::OnAdded(const ParticleCollision collision, const uint32_t particleCount) {
    _objects.Add(collision, particleCount);
}

void GpuContacts::OnRemoved(const ParticleCollision collision, const uint32_t particleCount) {
    _objects.Remove(collision, particleCount);
}

bool GpuContacts::CanParticlesTouch() const {
    return _objects.CanParticlesTouch();
}

#pragma endregion

#pragma region Steps

ContactStepSizes GpuContacts::PrepareStep(const GpuParticleMirror& particles) {
    const auto [largestRadius, largestSelfDistance]{_objects.FindLargestSizes(particles.GetRadii(), particles.GetSelfDistances())};
    // As large as the furthest that two particles touch: the ones touching a particle are in its cell or around it.
    return {.InverseCellSize = 1.f / std::max(2.f * largestRadius, largestSelfDistance),
            .SlotMask = _slotCount - 1,
            .LargestRadius = largestRadius,
            .InverseRegionSize = 1.f / std::max(MinRegionSize, RegionSizeInRadii * largestRadius)};
}

void GpuContacts::Bind() const {
    _device.GetCommands().BindStorageBuffer(VE::Bindings::ParticleHeadBinding, _headBuffer);
}

uint32_t GpuContacts::FindCandidates(const uint32_t particleCount) {
    // The particles that collide with everything always look: only the ones of the objects are to be told apart.
    if (!_objects.HasGroupedParticles()) {
        return 0;
    }
    auto& commands{_device.GetCommands()};
    commands.Copy(_unmarkedRegionBuffer, 0, _regionBuffer, 0, _regionBuffer.GetBytes());
    commands.BindStorageBuffer(VE::Bindings::ParticleRegionBinding, _regionBuffer);
    commands.Use(_regionPipeline);
    for (const auto isMarking : {true, false}) {
        commands.SetPushConstants(RegionConstants{.IsMarking = isMarking ? 1u : 0u});
        commands.DispatchFor(particleCount);
    }
    return 2;
}

uint32_t GpuContacts::Solve(GpuParticleBuffers& particles) {
    const auto particleCount{static_cast<uint32_t>(particles.GetCount())};
    auto& commands{_device.GetCommands()};
    // The grid, from scratch: the particles are not where they were in the substep before.
    commands.Clear(_headBuffer, 0, _headBuffer.GetBytes(), NoParticle);
    commands.Use(_gridPipeline);
    commands.DispatchFor(particleCount);

    commands.BindStorageBuffer(VE::Bindings::ParticleMovedBinding, _movedBuffer);
    commands.BindStorageBuffer(VE::Bindings::ParticleContactPositionBinding, particles.GetNextPositionBuffer());
    commands.Use(_contactPipeline);
    commands.SetPushConstants(ContactConstants{.ReadDivisor = _readDivisor});
    commands.DispatchFor(particleCount);
    commands.Use(_contactVelocityPipeline);
    commands.SetPushConstants(ContactConstants{.ReadDivisor = _readDivisor});
    commands.DispatchFor(particleCount);

    // The written positions are read, and the divisor of this substep is read in the next.
    particles.SwapPositions();
    _readDivisor = 1 - _readDivisor;
    return 3;
}

uint32_t GpuContacts::ReadCandidateParticleCount(const GpuParticleBuffers& particles) const {
    if (!CanParticlesTouch()) {
        return 0;
    }
    const auto contactData{particles.ReadContactData()};
    const auto groups{particles.GetMirror().GetGroups()};
    const auto radii{particles.GetMirror().GetRadii()};
    const auto selfDistances{particles.GetMirror().GetSelfDistances()};
    uint32_t count{0};
    for (auto particle{0uz}; particle < particles.GetCount(); ++particle) {
        const auto isCandidate{groups[particle] == 0 || (contactData[ContactDataSize * particle + GroupOffset] & CandidateBit) != 0};
        count += (radii[particle] > 0.f || selfDistances[particle] > 0.f) && isCandidate ? 1 : 0;
    }
    return count;
}

#pragma endregion
