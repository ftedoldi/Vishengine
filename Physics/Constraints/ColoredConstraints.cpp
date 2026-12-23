#include "ColoredConstraints.h"

#include "Physics/Constraints/ConstraintConstants.h"

#include <algorithm>
#include <cassert>

namespace {

using VE::Constraint::NoColor;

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
    _takenColors.GrowTo(inverseMasses.size());
    for (uint32_t i{0}; i < count; ++i) {
        const auto& constraint{constraints[i]};
        assert(constraint.First < inverseMasses.size() && constraint.Second < inverseMasses.size());
        assert(constraint.RestLength >= 0.f && constraint.Compliance >= 0.f);
        _constraints[*first + i] = constraint;
        _colors[*first + i] = _takenColors.Take(constraint.First, constraint.Second, inverseMasses);
    }
    _isSortedStale = true;
    return {.First = *first, .Count = count};
}

void ColoredConstraints::Remove(const ConstraintRange constraints) {
    if (constraints.Count == 0) {
        return;
    }
    for (auto i{constraints.First}; i < constraints.First + constraints.Count; ++i) {
        _takenColors.GiveBack(_constraints[i].First, _constraints[i].Second, _colors[i]);
        _colors[i] = NoColor;
    }
    std::fill_n(_constraints.begin() + constraints.First, constraints.Count, FreeConstraint);
    _ranges.Free(constraints.First, constraints.Count);
    _isSortedStale = true;
}

void ColoredConstraints::FreeParticleColors(const ParticleRange particles) {
    _takenColors.Free(particles);
}

ConstraintsByColor ColoredConstraints::SortByColor() {
    if (!_isSortedStale) {
        return {.Constraints = _sorted, .ColorStarts = _colorStarts, .WasSortedNow = false};
    }
    _colorStarts = VE::ColorSort::Sort<DistanceConstraint>(_constraints, _colors, _sorted);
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
