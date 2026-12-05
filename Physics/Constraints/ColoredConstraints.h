#pragma once

#include "DataStructures/RangeAllocator.h"
#include "Physics/Constraints/ConstraintConstants.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleRange.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// The constraints that move something, sorted by color: the ones of color c are from Constraints[ColorStarts[c]] to
// Constraints[ColorStarts[c + 1]]. Valid until they are sorted again.
struct ConstraintsByColor {
    std::span<const DistanceConstraint> Constraints{};

    // VE::Constraint::ColorCount + 1 of them: the last is where the constraints end.
    std::span<const uint32_t> ColorStarts{};

    // Sorted again by this call: any was added or removed since the last one.
    bool WasSortedNow{};
};

// The distance constraints, each with a color: no two of a color move the same particle. A color is taken when a constraint
// is added and never changes. Bookkeeping only, for both solvers. See Docs/Physics.md.
class ColoredConstraints {
public:
#pragma region Constraints

    // inverseMasses: of all the particles. A fixed particle takes no color.
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    void Remove(ConstraintRange constraints);

    // The particles were added or removed: their places take every color again.
    void FreeParticleColors(ParticleRange particles);

    // Sorted again only if any was added or removed since the last call.
    [[nodiscard]] ConstraintsByColor SortByColor();

#pragma endregion

#pragma region Getters

    // In their places, also the free ones: constraints of a particle with itself.
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    // NoColor for the ones between two fixed particles, and for the free places.
    [[nodiscard]] std::span<const uint8_t> GetColors() const;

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
