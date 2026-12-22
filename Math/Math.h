#pragma once

#include <algorithm>
#include <limits>

namespace Math {

/**
 * \brief How much two numbers up to 1 may differ and still be the same: room for the rounding of some tens of
 *  operations.
 */
constexpr float Tolerance{1.e-5f};

/**
 * \brief Gives a number without its sign.
 * \param value The number.
 * \return The number, or its opposite when it is negative.
 */
[[nodiscard]] constexpr float Abs(const float value) {
    // Not std::abs, which is constexpr since C++23 but not for clang with libstdc++: the one of CLion and clang-tidy.
    return value < 0.f ? -value : value;
}

/**
 * \brief Gives the tolerance between two numbers: the given one up to 1, and a larger one for larger numbers.
 * \param first The first number.
 * \param second The second number.
 * \param tolerance How much two numbers up to 1 may differ.
 * \return How much the two numbers may differ. With Tolerance it is 0.01 around 1000.
 */
[[nodiscard]] constexpr float ScaleTolerance(const float first, const float second, const float tolerance) {
    return tolerance * std::max({1.f, Abs(first), Abs(second)});
}

#pragma region Comparisons

/**
 * \brief Tells whether two numbers that were computed are the same but for rounding. Where a number is only assigned,
 *  or where a little more would be wrong, compare exactly.
 * \param first The first number.
 * \param second The second number.
 * \param tolerance How much two numbers up to 1 may differ. Larger ones may differ by more.
 * \return Whether they are the same. Two infinities of the same sign are, and a NaN is not the same as any number.
 */
[[nodiscard]] constexpr bool IsNearlyEqual(const float first, const float second, const float tolerance = Tolerance) {
    // Two infinities are equal, but their difference is not a number.
    if (first == second) {
        return true;
    }
    // Less than infinity: neither infinite nor a NaN.
    const float difference{Abs(first - second)};
    return difference < std::numeric_limits<float>::infinity() && difference <= ScaleTolerance(first, second, tolerance);
}

/**
 * \brief Tells whether a number is zero but for rounding.
 * \param value The number.
 * \param tolerance How far from zero the number may be.
 * \return Whether the number is nearly zero.
 */
[[nodiscard]] constexpr bool IsNearlyZero(const float value, const float tolerance = Tolerance) {
    return Abs(value) <= tolerance;
}

/**
 * \brief Tells whether a number is greater than another or equal to it. It may be less by rounding only.
 * \param first The number that should be the greater.
 * \param second The number to compare it with.
 * \param tolerance How much two numbers up to 1 may differ. Larger ones may differ by more.
 * \return Whether the first is greater or nearly equal.
 */
[[nodiscard]] constexpr bool IsGreaterOrEqual(const float first, const float second, const float tolerance = Tolerance) {
    return first >= second || IsNearlyEqual(first, second, tolerance);
}

/**
 * \brief Tells whether a number is less than another or equal to it. It may be greater by rounding only.
 * \param first The number that should be the lesser.
 * \param second The number to compare it with.
 * \param tolerance How much two numbers up to 1 may differ. Larger ones may differ by more.
 * \return Whether the first is less or nearly equal.
 */
[[nodiscard]] constexpr bool IsLesserOrEqual(const float first, const float second, const float tolerance = Tolerance) {
    return first <= second || IsNearlyEqual(first, second, tolerance);
}

#pragma endregion

}
