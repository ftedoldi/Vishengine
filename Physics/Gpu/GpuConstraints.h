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

/**
 * \brief The distance constraints of a solver on the GPU. The fewer their colors are, the less they cost. See
 *  ColoredConstraints.
 */
class GpuConstraints {
public:
    /**
     * \brief Makes it without constraints.
     * \param device The GPU device. It outlives the constraints.
     * \param spirvDirectory The directory of the compiled shaders.
     */
    GpuConstraints(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Constraints

    /**
     * \brief Adds constraints, which keep particles at a distance.
     * \param constraints The constraints. Their particles exist.
     * \param inverseMasses 1 / the mass of all the particles of the solver, in 1/kg, 0 for the fixed ones.
     * \return The places of the constraints, in the same order.
     */
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    /**
     * \brief Removes constraints. Their places are used again for the next ones.
     * \param constraints The places that Add() gave to the constraints.
     */
    void Remove(ConstraintRange constraints);

    /**
     * \brief Makes constraints of any color possible at some particles again, when the particles are added or removed.
     * \param particles The particles. No constraint is on them.
     */
    void FreeParticleColors(ParticleRange particles);

#pragma endregion

#pragma region Steps

    /**
     * \brief Sends the constraints to the GPU, if any was added or removed since the last time. It comes before a
     *  step.
     */
    void Upload();

    /**
     * \brief Lets the shaders find the constraints.
     */
    void Bind() const;

    /**
     * \brief Moves the particles towards the distances they are kept at, once in a substep. The constraints and the
     *  particles are bound.
     * \return How many dispatches it made.
     */
    [[nodiscard]] uint32_t Solve();

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells which constraints there are.
     * \return The constraint of each place. In a free place there is one that does nothing. Valid until constraints
     *  are added.
     */
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    /**
     * \brief Tells how many colors the constraints have.
     * \return One more than the largest color of a constraint, 0 when no constraint has one.
     */
    [[nodiscard]] uint32_t GetColorCount() const;

    /**
     * \brief Gives the constraints for who draws them. If they changed since the last time they are sent to the GPU
     *  now.
     * \return A buffer with what Get() returns.
     */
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
