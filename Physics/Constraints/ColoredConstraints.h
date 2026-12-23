#pragma once

#include "DataStructures/RangeAllocator.h"
#include "Physics/Constraints/ConstraintConstants.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleRange.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The constraints that move something, sorted by color. Valid until they are sorted again.
 */
struct ConstraintsByColor {
    std::span<const DistanceConstraint> Constraints{};

    /**
     * \brief The constraints of a color c go from ColorStarts[c] to ColorStarts[c + 1]. There are
     *  VE::Constraint::ColorCount + 1 of them: the last is where the constraints end.
     */
    std::span<const uint32_t> ColorStarts{};

    /**
     * \brief Whether this is a new order, because constraints were added or removed.
     */
    bool WasSortedNow{};

    /**
     * \brief Gives the constraints of a color.
     * \param color The color, less than VE::Constraint::ColorCount.
     * \return The constraints, none when no one has the color.
     */
    [[nodiscard]] std::span<const DistanceConstraint> GetColor(uint32_t color) const;
};

/**
 * \brief The distance constraints of a solver, each with a color: two of a color do not move the same particle, but
 *  for the serial color. See Docs/Physics.md.
 */
class ColoredConstraints {
public:
#pragma region Constraints

    /**
     * \brief Adds constraints, and gives each a color that it keeps.
     * \param constraints The constraints to add. Their particles exist.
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

    /**
     * \brief Gives the constraints sorted by color. It costs nothing when none was added or removed since the last
     *  time.
     * \return The constraints of each color.
     */
    [[nodiscard]] ConstraintsByColor SortByColor();

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells which constraints there are.
     * \return The constraint of each place. In a free place there is one of a particle with itself. Valid until
     *  constraints are added.
     */
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    /**
     * \brief Tells the colors of the constraints.
     * \return The color of each place, VE::Constraint::NoColor for the constraints between two fixed particles and the
     *  free places.
     */
    [[nodiscard]] std::span<const uint8_t> GetColors() const;

    /**
     * \brief Tells how many colors the constraints have.
     * \return One more than the largest color of a constraint, 0 when no constraint has one.
     */
    [[nodiscard]] uint32_t GetColorCount() const;

#pragma endregion

private:
    [[nodiscard]] uint8_t _takeColor(const DistanceConstraint& constraint, std::span<const float> inverseMasses);

    // A single array: all the fields of a constraint are always used together.
    std::vector<DistanceConstraint> _constraints{};

    std::vector<uint8_t> _colors{};

    // The colors already taken at each particle, a bit each.
    std::vector<uint64_t> _takenColors{};

    RangeAllocator _ranges{};

    std::vector<DistanceConstraint> _sorted{};

    std::array<uint32_t, VE::Constraint::ColorCount + 1> _colorStarts{};

    bool _isSortedStale{false};
};
