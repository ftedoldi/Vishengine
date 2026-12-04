#pragma once

#include "DataStructures/RangeAllocator.h"
#include "Physics/ParticleRange.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// Keeps two particles at a distance: a rod, a spring, a segment of a rope or a thread of a cloth.
struct DistanceConstraint {
    uint32_t First{};

    uint32_t Second{};

    float RestLength{};

    // How soft it is, the inverse of the stiffness, in meters per newton: 0 is a rigid rod, 0.01 a spring stretched by 1 cm by a force of
    // 1 N. It does not depend on the step nor on the substeps.
    float Compliance{0.f};
};

// The distance constraints of a solver, each with a color: no two of a color move the same particle (graph coloring), so that none of
// a color sees the corrections of another of that color. The ones of a color can then be solved in any order, or all at once, by
// several threads or on the GPU, with the same result.
// A constraint takes its color when it is added, the first that is free at the particles it moves, and gives it back when it is
// removed: nothing is ever colored again. The places of the removed constraints are given to the next ones: the others never move.
// It only does the bookkeeping, for the solver on the CPU and for the one on the GPU: it solves nothing.
class ColoredConstraints {
public:
    // The color of the constraints that found all the others taken at one of their particles, which more than 63 constraints move:
    // they are solved one after the other.
    static constexpr uint8_t SerialColor{63};

    static constexpr uint8_t NoColor{255};

#pragma region Constraints

    // inverseMasses: of all the particles of the solver. A fixed particle (0) is moved by no constraint, so it takes no color: any
    // number of constraints of a color can hold onto it.
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    void Remove(ConstraintRange constraints);

    // Particles that were added, or removed: no constraint moves them.
    void ForgetParticles(ParticleRange particles);

#pragma endregion

    // Sorts the constraints by color again, if any was added or removed since the last time. Returns whether it did.
    bool Sort();

#pragma region Getters

    // Also the free places, which hold constraints of a particle with itself, that do nothing.
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    // The color of each: NoColor for the ones that move nothing (between two fixed particles), and for the free places.
    [[nodiscard]] std::span<const uint8_t> GetColors() const;

    // How many colors there are, up to the last one that a constraint has.
    [[nodiscard]] uint32_t GetColorCount() const;

    // The constraints that move something, sorted by color: what a substep solves. As the last Sort() left them.
    [[nodiscard]] std::span<const DistanceConstraint> GetSorted() const;

    // Where the constraints of each color begin in GetSorted(), and where the ones of the next begin.
    [[nodiscard]] std::span<const uint32_t, SerialColor + 2> GetColorStarts() const;

#pragma endregion

private:
    // Gives a constraint the first color that no other constraint has at the particles it moves, and takes it there.
    [[nodiscard]] uint8_t _takeColor(const DistanceConstraint& constraint, std::span<const float> inverseMasses);

    // A single array: all the fields of a constraint are always used together.
    std::vector<DistanceConstraint> _constraints{};

    // For each of them.
    std::vector<uint8_t> _colors{};

    // For each particle, the colors of the constraints that move it: a bit for each color. Always 0 for a fixed particle.
    std::vector<uint64_t> _particleColors{};

    std::vector<DistanceConstraint> _sorted{};

    std::array<uint32_t, SerialColor + 2> _colorStarts{};

    bool _isSortedStale{false};

    // Which places are used, in _constraints.
    RangeAllocator _ranges{};
};
