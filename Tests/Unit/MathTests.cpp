#include "Math/Math.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

namespace {

constexpr float Infinity{std::numeric_limits<float>::infinity()};
constexpr float NotANumber{std::numeric_limits<float>::quiet_NaN()};

// The float that follows value.
float Next(const float value) {
    return std::nextafter(value, Infinity);
}

}

// They can be used in constant expressions.
static_assert(Math::IsNearlyEqual(1.f, 1.f));
static_assert(!Math::IsNearlyEqual(1.f, 1.001f));
static_assert(Math::IsNearlyZero(0.f));

TEST(Math, NearlyEqualAbsorbsRounding) {
    float sum{0.f};
    for (int i{0}; i < 10; ++i) {
        sum += 0.1f;
    }
    EXPECT_TRUE(Math::IsNearlyEqual(sum, 1.f));
    EXPECT_NE(Next(1.f), 1.f);
    EXPECT_TRUE(Math::IsNearlyEqual(Next(1.f), 1.f));
    EXPECT_TRUE(Math::IsNearlyEqual(1.f + 50.f * std::numeric_limits<float>::epsilon(), 1.f));
}

TEST(Math, NearlyEqualRejectsRealDifferences) {
    EXPECT_FALSE(Math::IsNearlyEqual(1.f, 1.0001f));
    EXPECT_FALSE(Math::IsNearlyEqual(-1.f, 1.f));
    EXPECT_FALSE(Math::IsNearlyEqual(0.f, 1.e-4f));
}

TEST(Math, TheToleranceGrowsWithTheNumbers) {
    // An absolute tolerance of 1e-5 would be less than the distance between two floats around 1000.
    EXPECT_TRUE(Math::IsNearlyEqual(Next(1000.f), 1000.f));
    EXPECT_TRUE(Math::IsNearlyEqual(1000.f, 1000.005f));
    EXPECT_FALSE(Math::IsNearlyEqual(1000.f, 1000.02f));
    EXPECT_TRUE(Math::IsNearlyEqual(-1.e6f, -1.e6f - 5.f));
    EXPECT_FALSE(Math::IsNearlyEqual(-1.e6f, -1.e6f - 20.f));
}

TEST(Math, TheToleranceIsAbsoluteBelowOne) {
    EXPECT_TRUE(Math::IsNearlyEqual(0.f, 1.e-6f));
    EXPECT_TRUE(Math::IsNearlyEqual(1.e-6f, -1.e-6f));
    EXPECT_FALSE(Math::IsNearlyEqual(1.e-3f, 2.e-3f));
}

TEST(Math, NearlyEqualIsSymmetric) {
    EXPECT_TRUE(Math::IsNearlyEqual(1000.f, 1000.005f));
    EXPECT_TRUE(Math::IsNearlyEqual(1000.005f, 1000.f));
    EXPECT_FALSE(Math::IsNearlyEqual(1.f, 2.f));
    EXPECT_FALSE(Math::IsNearlyEqual(2.f, 1.f));
}

TEST(Math, TheToleranceCanBeGiven) {
    EXPECT_TRUE(Math::IsNearlyEqual(0.5f, 1.f, 0.5f));
    EXPECT_FALSE(Math::IsNearlyEqual(0.5f, 1.f, 0.4f));
    EXPECT_FALSE(Math::IsNearlyEqual(1.f, 1.f + 1.e-6f, 1.e-8f));
}

TEST(Math, NearlyZero) {
    EXPECT_TRUE(Math::IsNearlyZero(0.f));
    EXPECT_TRUE(Math::IsNearlyZero(1.e-6f));
    EXPECT_TRUE(Math::IsNearlyZero(-1.e-6f));
    EXPECT_FALSE(Math::IsNearlyZero(1.e-4f));
    EXPECT_FALSE(Math::IsNearlyZero(-1.e-4f));
    EXPECT_TRUE(Math::IsNearlyZero(0.05f, 0.1f));
}

TEST(Math, GreaterOrEqual) {
    EXPECT_TRUE(Math::IsGreaterOrEqual(2.f, 1.f));
    EXPECT_TRUE(Math::IsGreaterOrEqual(1.f, 1.f));
    EXPECT_FALSE(Math::IsGreaterOrEqual(1.f, 2.f));
    EXPECT_TRUE(Math::IsGreaterOrEqual(1.f, Next(1.f))) << "less by rounding only";
    EXPECT_FALSE(Math::IsGreaterOrEqual(1.f, 1.001f));
    EXPECT_TRUE(Math::IsGreaterOrEqual(1.f, 1.1f, 0.2f));
}

TEST(Math, LesserOrEqual) {
    EXPECT_TRUE(Math::IsLesserOrEqual(1.f, 2.f));
    EXPECT_TRUE(Math::IsLesserOrEqual(1.f, 1.f));
    EXPECT_FALSE(Math::IsLesserOrEqual(2.f, 1.f));
    EXPECT_TRUE(Math::IsLesserOrEqual(Next(1.f), 1.f)) << "greater by rounding only";
    EXPECT_FALSE(Math::IsLesserOrEqual(1.001f, 1.f));
    EXPECT_TRUE(Math::IsLesserOrEqual(1.1f, 1.f, 0.2f));
}

TEST(Math, InfinitiesAreOnlyEqualToThemselves) {
    EXPECT_TRUE(Math::IsNearlyEqual(Infinity, Infinity));
    EXPECT_FALSE(Math::IsNearlyEqual(Infinity, -Infinity));
    EXPECT_FALSE(Math::IsNearlyEqual(Infinity, std::numeric_limits<float>::max()));
    EXPECT_FALSE(Math::IsNearlyEqual(1.f, Infinity));
    EXPECT_FALSE(Math::IsNearlyZero(Infinity));
    EXPECT_TRUE(Math::IsGreaterOrEqual(Infinity, 1.f));
    EXPECT_FALSE(Math::IsLesserOrEqual(Infinity, 1.f));
}

TEST(Math, ComparisonsWithNanAreFalse) {
    EXPECT_FALSE(Math::IsNearlyEqual(NotANumber, NotANumber));
    EXPECT_FALSE(Math::IsNearlyEqual(NotANumber, 0.f));
    EXPECT_FALSE(Math::IsNearlyZero(NotANumber));
    EXPECT_FALSE(Math::IsGreaterOrEqual(NotANumber, 0.f));
    EXPECT_FALSE(Math::IsLesserOrEqual(NotANumber, 0.f));
}
