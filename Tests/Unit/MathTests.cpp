#include "Math/Math.h"

#include <gtest/gtest.h>

#include <limits>

TEST(Math, NearlyEqualAcceptsDifferencesUpToTheTolerance) {
    EXPECT_TRUE(Math::IsNearlyEqual(1.f, 1.f));
    EXPECT_TRUE(Math::IsNearlyEqual(1.f, 1.5f, 0.5f));
    EXPECT_FALSE(Math::IsNearlyEqual(1.f, 1.5f, 0.49f));
}

TEST(Math, NearlyEqualIsSymmetric) {
    EXPECT_TRUE(Math::IsNearlyEqual(-2.f, -1.f, 1.f));
    EXPECT_TRUE(Math::IsNearlyEqual(-1.f, -2.f, 1.f));
}

TEST(Math, DefaultToleranceIsVerySmall) {
    EXPECT_TRUE(Math::IsNearlyEqual(0.f, 1.e-9f));
    EXPECT_FALSE(Math::IsNearlyEqual(0.f, 1.e-6f));
}

TEST(Math, GreaterOrEqual) {
    EXPECT_TRUE(Math::IsGreaterOrEqual(2.f, 1.f));
    EXPECT_TRUE(Math::IsGreaterOrEqual(1.f, 1.f));
    EXPECT_FALSE(Math::IsGreaterOrEqual(1.f, 2.f));
    EXPECT_TRUE(Math::IsGreaterOrEqual(1.f, 1.1f, 0.2f));
}

TEST(Math, LesserOrEqual) {
    EXPECT_TRUE(Math::IsLesserOrEqual(1.f, 2.f));
    EXPECT_TRUE(Math::IsLesserOrEqual(1.f, 1.f));
    EXPECT_FALSE(Math::IsLesserOrEqual(2.f, 1.f));
    EXPECT_TRUE(Math::IsLesserOrEqual(1.1f, 1.f, 0.2f));
}

TEST(Math, ComparisonsWithNanAreFalse) {
    constexpr float nan{std::numeric_limits<float>::quiet_NaN()};
    EXPECT_FALSE(Math::IsNearlyEqual(nan, nan));
    EXPECT_FALSE(Math::IsGreaterOrEqual(nan, 0.f));
    EXPECT_FALSE(Math::IsLesserOrEqual(nan, 0.f));
}
