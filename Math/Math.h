#pragma once

#include <algorithm>
#include <limits>

namespace Math {

// How much two floats may differ and still be the same number. A float has about 7 significant digits (two consecutive
// ones around 1 differ by 1.2e-7), and every operation may lose the last one: this leaves room for some tens of them.
constexpr float Tolerance{1.e-5f};

// As std::abs, which is constexpr since C++23 but not for clang with libstdc++: the one of CLion and clang-tidy.
[[nodiscard]] constexpr float Abs(const float value) {
    return value < 0.f ? -value : value;
}

// The tolerance for numbers as large as first and second. Up to 1 it is absolute; above it grows with them, as the
// distance between two consecutive floats does: around 1000 the default is 0.01.
[[nodiscard]] constexpr float ScaleTolerance(const float first, const float second, const float tolerance) {
    return tolerance * std::max({1.f, Abs(first), Abs(second)});
}

#pragma region Comparisons

// For what was computed. An exact comparison stays right for a value that is assigned and never computed (a 0 that means
// "none"), where both answers are equally good at the threshold, and where accepting a little more would be wrong.
[[nodiscard]] constexpr bool IsNearlyEqual(const float first, const float second, const float tolerance = Tolerance) {
    // Two infinities are equal, but their difference is not a number.
    if (first == second) {
        return true;
    }
    // Less than infinity: neither infinite nor a NaN.
    const float difference{Abs(first - second)};
    return difference < std::numeric_limits<float>::infinity() && difference <= ScaleTolerance(first, second, tolerance);
}

[[nodiscard]] constexpr bool IsNearlyZero(const float value, const float tolerance = Tolerance) {
    return Abs(value) <= tolerance;
}

// Greater, or less by rounding only.
[[nodiscard]] constexpr bool IsGreaterOrEqual(const float first, const float second, const float tolerance = Tolerance) {
    return first >= second || IsNearlyEqual(first, second, tolerance);
}

// Less, or greater by rounding only.
[[nodiscard]] constexpr bool IsLesserOrEqual(const float first, const float second, const float tolerance = Tolerance) {
    return first <= second || IsNearlyEqual(first, second, tolerance);
}

#pragma endregion

}
