#pragma once

#include "Physics/Particles/ParticleSolver.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <cstdint>
#include <filesystem>
#include <span>

class GpuDevice;
class GpuParticleBuffers;

// What the shaders of a step need of the grid: see ParticleStep.glsl.
struct ContactStepSizes {
    float InverseCellSize{};
    uint32_t SlotMask{};
    float LargestRadius{};
    float InverseRegionSize{};
};

// The contacts between the particles of a GpuParticleSolver: which particles look for others in a step (ParticleRegions.glsl),
// the grid they are found in (ParticleGrid.glsl, ParticleCells.glsl), and the contacts of a substep (ParticleContacts.glsl,
// ParticleContactVelocities.glsl). See Docs/Physics.md.
class GpuContacts {
public:
    // spirvDirectory: where its compute shaders are.
    GpuContacts(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Objects

    // For capacity particles.
    void Grow(uint32_t capacity);

    void OnAdded(ParticleCollision collision, uint32_t count);

    void OnRemoved(ParticleCollision collision, uint32_t count);

    // Whether any two particles can touch: the steps then look for the contacts between particles.
    [[nodiscard]] bool CanParticlesTouch() const;

#pragma endregion

#pragma region Steps

    // radii, selfDistances: of all the particles.
    [[nodiscard]] ContactStepSizes PrepareStep(std::span<const float> radii, std::span<const float> selfDistances);

    void Bind() const;

    // Marks the particles of the objects that have something else to touch in the step. Binds its own buffer where the
    // constraints are. Returns how many dispatches it made.
    [[nodiscard]] uint32_t FindSearchingParticles(uint32_t particleCount);

    // The end of a substep: the particles out of each other and of the colliders, and their velocities. Binds its own buffers
    // where the constraints and the fixed moves are, and swaps the positions. Returns how many dispatches it made.
    [[nodiscard]] uint32_t Solve(GpuParticleBuffers& particles);

    // For the tests: always waits.
    [[nodiscard]] uint32_t ReadSearchedParticleCount(const GpuParticleBuffers& particles) const;

#pragma endregion

private:
    GpuDevice& _device;

    GpuPipeline _regionShader;

    GpuPipeline _gridShader;

    GpuPipeline _contactShader;

    GpuPipeline _contactVelocityShader;

    // What the contact shader leaves of each particle to the velocity shader: see ParticleMoved.glsl.
    GpuBuffer _movedBuffer;

    // The first particle of each slot of the grid.
    GpuBuffer _headBuffer;

    // See ParticleRegions.glsl. As many slots as the grid.
    GpuBuffer _regionBuffer;

    // What the region buffer holds before a group marks it: copied to it at every step, on the GPU.
    GpuBuffer _unmarkedRegionBuffer;

    uint32_t _slotCount{0};

    // Which of the two crowdings of each particle is of the last substep: see ParticlePairs.glsl.
    uint32_t _readCrowding{0};

    uint32_t _looseCollidingCount{0};

    uint32_t _collidingObjectCount{0};

    uint32_t _selfObjectCount{0};

    float _largestRadius{0.f};

    float _largestSelfDistance{0.f};

    bool _areLargestSizesStale{false};
};
