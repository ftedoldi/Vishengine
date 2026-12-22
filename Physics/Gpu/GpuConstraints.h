#pragma once

#include "Physics/Constraints/ColoredConstraints.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleRange.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <cstdint>
#include <filesystem>
#include <span>

/// @brief The distance constraints of a GpuParticleSolver, solved on the GPU a color at a time. See ColoredConstraints.
class GpuConstraints {
public:
    /// @param spirvDirectory Where the compiled shaders are.
    GpuConstraints(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Constraints

    /// @param inverseMasses Of all the particles of the solver.
    /// @pre The particles of the constraints exist.
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    void Remove(ConstraintRange constraints);

    /// @brief The particles were added or removed: constraints of any color can be added to them.
    void FreeParticleColors(ParticleRange particles);

#pragma endregion

#pragma region Steps

    /// @brief Sends them, if any was added or removed.
    void Upload();

    void Bind() const;

    /// @brief Moves the particles towards the distances they are kept at.
    /// @return How many dispatches it made.
    [[nodiscard]] uint32_t Solve();

#pragma endregion

#pragma region Getters

    /// @brief All of them in their places, with the free ones.
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    [[nodiscard]] uint32_t GetColorCount() const;

    /// @brief What Get() returns, for drawing. Sent now if they changed.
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
