#pragma once

#include "DataStructures/RangeAllocator.h"
#include "Physics/Particles/ParticleRange.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// Keeps two particles at a distance: a rod, a spring, a segment of a rope or a thread of a cloth.
struct DistanceConstraint {
    uint32_t First{};

    uint32_t Second{};

    float RestLength{};

    // The inverse of the stiffness, in meters per newton: 0 is a rigid rod. Independent of the step and the substeps.
    float Compliance{0.f};
};

// The distance constraints, each with a color: no two of a color move the same particle. A color is taken when a constraint
// is added and never changes. Bookkeeping only, for both solvers. See Docs/Physics.md.
class ColoredConstraints {
public:
    // Of the constraints that found all the colors taken (a particle that more than 63 move): solved one by one.
    static constexpr uint8_t SerialColor{63};

    static constexpr uint8_t NoColor{255};

#pragma region Constraints

    // inverseMasses: of all the particles. A fixed particle takes no color.
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    void Remove(ConstraintRange constraints);

    void ForgetParticles(ParticleRange particles);

#pragma endregion

    // If any was added or removed since the last time. Returns whether it did.
    bool Sort();

#pragma region Getters

    // Also of the free places: constraints of a particle with itself.
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    // NoColor for the ones between two fixed particles, and for the free places.
    [[nodiscard]] std::span<const uint8_t> GetColors() const;

    [[nodiscard]] uint32_t GetColorCount() const;

    // The ones that move something, sorted by color, as the last Sort() left them.
    [[nodiscard]] std::span<const DistanceConstraint> GetSorted() const;

    // Where each color begins in GetSorted(), and one more.
    [[nodiscard]] std::span<const uint32_t, SerialColor + 2> GetColorStarts() const;

#pragma endregion

private:
    [[nodiscard]] uint8_t _takeColor(const DistanceConstraint& constraint, std::span<const float> inverseMasses);

    // A single array: all the fields of a constraint are always used together.
    std::vector<DistanceConstraint> _constraints{};

    std::vector<uint8_t> _colors{};

    // A bit for each color of the constraints that move each particle.
    std::vector<uint64_t> _particleColors{};

    std::vector<DistanceConstraint> _sorted{};

    std::array<uint32_t, SerialColor + 2> _colorStarts{};

    bool _isSortedStale{false};

    RangeAllocator _ranges{};
};
