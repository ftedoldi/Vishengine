#pragma once

#include "Physics/Constraints/ColoredConstraints.h"
#include "Physics/Particles/ParticleRange.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <cstdint>
#include <filesystem>
#include <span>

class GpuDevice;

// The distance constraints of a GpuParticleSolver: sorted by color on the GPU, and solved there a color at a time
// (ParticleConstraints.glsl).
class GpuConstraints {
public:
    // spirvDirectory: where its compute shader is.
    GpuConstraints(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Constraints

    // inverseMasses: of all the particles. The particles must exist.
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    void Remove(ConstraintRange constraints);

    // The particles were added or removed: their places take every color again.
    void FreeParticleColors(ParticleRange particles);

#pragma endregion

#pragma region Steps

    // Sends them sorted by color, if any was added or removed.
    void Upload();

    void Bind() const;

    // Uses its shader. Returns how many dispatches it made.
    [[nodiscard]] uint32_t Solve();

#pragma endregion

#pragma region Getters

    // Also of the free places.
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    [[nodiscard]] uint32_t GetColorCount() const;

    // All the constraints, in their places, for drawing. Sent now if they changed.
    [[nodiscard]] const GpuBuffer& GetDrawnBuffer();

#pragma endregion

private:
    GpuDevice& _device;

    GpuPipeline _pipeline;

    ColoredConstraints _constraints{};

    // Sorted by color.
    GpuBuffer _sortedBuffer;

    // In their places, for drawing.
    GpuBuffer _drawnBuffer;

    bool _isDrawnBufferStale{true};
};
