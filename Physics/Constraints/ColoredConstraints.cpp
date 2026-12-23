#include "ColoredConstraints.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <limits>
#include <numeric>

namespace {

using VE::Constraint::NoColor;
using VE::Constraint::SerialColor;

// A bit for each color in the masks of the particles.
static_assert(VE::Constraint::ColorCount == std::numeric_limits<uint64_t>::digits);

// A free place for a constraint: between a particle and itself, it has no direction to push along, and does nothing.
constexpr DistanceConstraint FreeConstraint{};

}

std::span<const DistanceConstraint> ConstraintsByColor::GetColor(const uint32_t color) const {
    return Constraints.subspan(ColorStarts[color], ColorStarts[color + 1] - ColorStarts[color]);
}

#pragma region Constraints

ConstraintRange ColoredConstraints::Add(const std::span<const DistanceConstraint> constraints, const std::span<const float> inverseMasses) {
    if (constraints.empty()) {
        return {};
    }
    const auto count{static_cast<uint32_t>(constraints.size())};
    auto first{_ranges.Allocate(count)};
    if (!first) {
        _constraints.resize(_ranges.GrowToFit(count), FreeConstraint);
        _colors.resize(_constraints.size(), NoColor);
        first = _ranges.Allocate(count);
    }
    // The particles added since the last time have no colors.
    if (_takenColors.size() < inverseMasses.size()) {
        _takenColors.resize(inverseMasses.size(), 0);
    }
    for (uint32_t i{0}; i < count; ++i) {
        const auto& constraint{constraints[i]};
        assert(constraint.First < inverseMasses.size() && constraint.Second < inverseMasses.size());
        assert(constraint.RestLength >= 0.f && constraint.Compliance >= 0.f);
        _constraints[*first + i] = constraint;
        _colors[*first + i] = _takeColor(constraint, inverseMasses);
    }
    _isSortedStale = true;
    return {.First = *first, .Count = count};
}

void ColoredConstraints::Remove(const ConstraintRange constraints) {
    if (constraints.Count == 0) {
        return;
    }
    for (auto i{constraints.First}; i < constraints.First + constraints.Count; ++i) {
        // Its color is free again at its particles. Not the serial one, which other constraints may have there. (A fixed particle has
        // no colors to give back.)
        if (const auto color{_colors[i]}; color < SerialColor) {
            _takenColors[_constraints[i].First] &= ~(uint64_t{1} << color);
            _takenColors[_constraints[i].Second] &= ~(uint64_t{1} << color);
        }
        _colors[i] = NoColor;
    }
    std::fill_n(_constraints.begin() + constraints.First, constraints.Count, FreeConstraint);
    _ranges.Free(constraints.First, constraints.Count);
    _isSortedStale = true;
}

void ColoredConstraints::FreeParticleColors(const ParticleRange particles) {
    // The ones that no constraint was ever added after have none to free.
    const auto end{std::min<std::size_t>(particles.First + particles.Count, _takenColors.size())};
    for (std::size_t i{particles.First}; i < end; ++i) {
        _takenColors[i] = 0;
    }
}

ConstraintsByColor ColoredConstraints::SortByColor() {
    if (!_isSortedStale) {
        return {.Constraints = _sorted, .ColorStarts = _colorStarts, .WasSortedNow = false};
    }
    // A counting sort: how many of each color, where each color begins, then each constraint in its place.
    _colorStarts.fill(0);
    for (const auto color : _colors) {
        if (color != NoColor) {
            ++_colorStarts[color + 1];
        }
    }
    std::partial_sum(_colorStarts.begin(), _colorStarts.end(), _colorStarts.begin());
    _sorted.resize(_colorStarts.back());
    auto next{_colorStarts};
    for (auto i{0uz}; i < _constraints.size(); ++i) {
        if (const auto color{_colors[i]}; color != NoColor) {
            _sorted[next[color]++] = _constraints[i];
        }
    }
    _isSortedStale = false;
    return {.Constraints = _sorted, .ColorStarts = _colorStarts, .WasSortedNow = true};
}

#pragma endregion

#pragma region Getters

std::span<const DistanceConstraint> ColoredConstraints::Get() const {
    return _constraints;
}

std::span<const uint8_t> ColoredConstraints::GetColors() const {
    return _colors;
}

uint32_t ColoredConstraints::GetColorCount() const {
    uint32_t count{0};
    for (const auto color : _colors) {
        if (color != NoColor) {
            count = std::max(count, color + 1u);
        }
    }
    return count;
}

#pragma endregion

uint8_t ColoredConstraints::_takeColor(const DistanceConstraint& constraint, const std::span<const float> inverseMasses) {
    const auto movesFirst{inverseMasses[constraint.First] > 0.f};
    const auto movesSecond{inverseMasses[constraint.Second] > 0.f};
    // Between a particle and itself, or between two fixed ones: nothing to solve.
    if (constraint.First == constraint.Second || (!movesFirst && !movesSecond)) {
        return NoColor;
    }
    const auto taken{(movesFirst ? _takenColors[constraint.First] : 0) | (movesSecond ? _takenColors[constraint.Second] : 0)};
    // The first that is free at both: as many as the bits that are set before the first that is not.
    const auto color{static_cast<uint8_t>(std::min(std::countr_one(taken), int{SerialColor}))};
    if (movesFirst) {
        _takenColors[constraint.First] |= uint64_t{1} << color;
    }
    if (movesSecond) {
        _takenColors[constraint.Second] |= uint64_t{1} << color;
    }
    return color;
}
