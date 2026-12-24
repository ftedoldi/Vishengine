#include "Math/Geometry.h"
#include "Support/GlmTesting.h"

#include <gtest/gtest.h>

#include <cmath>

namespace {

constexpr float Tolerance{1e-6f};

// Each pair the other way around too: the distance does not depend on which segment is the first.
float FindBothWays(const glm::vec3 startA, const glm::vec3 motionA, const glm::vec3 startB, const glm::vec3 motionB) {
    const auto distance{Math::FindDistanceBetweenSegments(startA, motionA, startB, motionB)};
    EXPECT_NEAR(distance, Math::FindDistanceBetweenSegments(startB, motionB, startA, motionA), Tolerance);
    return distance;
}

}

TEST(Geometry, PointBesideASegmentIsAsFarAsItsSide) {
    EXPECT_NEAR(Math::FindDistanceToSegment({1.f, 2.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), 2.f, Tolerance);
}

TEST(Geometry, PointBeyondASegmentIsAsFarAsItsEnd) {
    EXPECT_NEAR(Math::FindDistanceToSegment({5.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), 3.f, Tolerance);
    EXPECT_NEAR(Math::FindDistanceToSegment({-1.f, 1.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), std::sqrt(2.f), Tolerance);
}

TEST(Geometry, SegmentOfNoLengthIsAPointForAPoint) {
    EXPECT_NEAR(Math::FindDistanceToSegment({0.f, 3.f, 4.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}), 5.f, Tolerance);
}

TEST(Geometry, SquaredDistanceToSegmentIsTheSquareOfTheDistance) {
    EXPECT_NEAR(Math::FindSquaredDistanceToSegment({1.f, 2.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), 4.f, Tolerance);
    EXPECT_NEAR(Math::FindSquaredDistanceToSegment({5.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), 9.f, Tolerance);
    // Behind the start.
    EXPECT_NEAR(Math::FindSquaredDistanceToSegment({-1.f, 1.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), 2.f, Tolerance);
}

TEST(Geometry, PointBesideTheStartIsAsFarOnEitherSideOfIt) {
    // The segment goes by the point almost square to it, just towards it or just away: the share is 1e-7 or clamped to 0, and the
    // distance is the same.
    const auto towards{Math::FindSquaredDistanceToSegment({0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {1.f, -1e-7f, 0.f})};
    const auto away{Math::FindSquaredDistanceToSegment({0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {1.f, 1e-7f, 0.f})};
    EXPECT_NEAR(towards, 1.f, Tolerance);
    EXPECT_NEAR(away, 1.f, Tolerance);
}

TEST(Geometry, SegmentWhoseLengthIsAlmostNothingIsAlmostAPoint) {
    // Its length squared rounds to zero: a point.
    EXPECT_NEAR(Math::FindSquaredDistanceToSegment({0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {1e-30f, 0.f, 0.f}), 1.f, Tolerance);
    // It does not, but a division by it is huge: clamped to its end, which is almost its start.
    EXPECT_NEAR(Math::FindSquaredDistanceToSegment({5.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {1e-20f, 0.f, 0.f}), 25.f, Tolerance);
}

TEST(Geometry, SegmentsThatCrossAreAsFarAsTheGapBetweenThem) {
    // One along x, one along y a meter above it.
    EXPECT_NEAR(FindBothWays({-1.f, 0.f, 0.f}, {2.f, 0.f, 0.f}, {0.f, -1.f, 1.f}, {0.f, 2.f, 0.f}), 1.f, Tolerance);
    // And through it.
    EXPECT_NEAR(FindBothWays({-1.f, 0.f, 0.f}, {2.f, 0.f, 0.f}, {0.f, -1.f, 0.f}, {0.f, 2.f, 0.f}), 0.f, Tolerance);
}

TEST(Geometry, SegmentsThatDoNotReachEachOtherAreAsFarAsTheirEnds) {
    // The lines cross at (3, 0, 0), beyond the end of the first and before the start of the second.
    EXPECT_NEAR(FindBothWays({0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {3.f, 1.f, 0.f}, {0.f, 1.f, 0.f}), std::sqrt(5.f), Tolerance);
}

TEST(Geometry, ParallelSegmentsSideBySideAreAsFarAsTheirLines) {
    EXPECT_NEAR(FindBothWays({0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}, {1.f, 1.f, 0.f}, {2.f, 0.f, 0.f}), 1.f, Tolerance);
    // Going opposite ways.
    EXPECT_NEAR(FindBothWays({0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}, {3.f, 1.f, 0.f}, {-2.f, 0.f, 0.f}), 1.f, Tolerance);
}

TEST(Geometry, ParallelSegmentsOneAfterTheOtherAreAsFarAsTheirNearestEnds) {
    EXPECT_NEAR(FindBothWays({0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {3.f, 1.f, 0.f}, {1.f, 0.f, 0.f}), std::sqrt(5.f), Tolerance);
}

TEST(Geometry, NearlyParallelSegmentsAreTakenAsParallel) {
    // The second rises by 1e-4 over a meter: rounding takes the denominator to zero, and they are parallel. Where it rises the closest
    // points are at the start, which is where a parallel pair looks.
    EXPECT_NEAR(FindBothWays({0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {1.f, 1e-4f, 0.f}), 1.f, Tolerance);
    // Where it goes down they are at the end, 0.9999 away: this is the error that Geometry.h admits, at most the length times 5e-4.
    constexpr float parallelError{5e-4f};
    EXPECT_NEAR(FindBothWays({0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {1.f, -1e-4f, 0.f}), 1.f - 1e-4f, parallelError);
}

TEST(Geometry, SegmentOfNoLengthIsAPointForASegment) {
    EXPECT_NEAR(FindBothWays({1.f, 1.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), 1.f, Tolerance);
    EXPECT_NEAR(FindBothWays({5.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}), 3.f, Tolerance);
}

TEST(Geometry, TwoSegmentsOfNoLengthAreTwoPoints) {
    EXPECT_NEAR(FindBothWays({0.f, 3.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 4.f}, {0.f, 0.f, 0.f}), 5.f, Tolerance);
}

TEST(Geometry, SegmentsAreAsCloseAsTheirPathsNotAsWhatGoesAlongThem) {
    // Through the same point, the first halfway and the second at its end: going together, the two are never closer than 0.71.
    EXPECT_NEAR(FindBothWays({-1.f, 0.f, 0.f}, {2.f, 0.f, 0.f}, {0.f, 2.f, 0.f}, {0.f, -2.f, 0.f}), 0.f, Tolerance);
}

TEST(Geometry, PointInsideATriangleIsClosestRightBelowIt) {
    EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, Math::FindClosestPointOnTriangle({0.5f, 2.f, 0.5f}, {0.f, 0.f, 0.f}, {2.f, 0.f, 0.f}, {0.f, 0.f, 2.f}),
                        glm::vec3(0.5f, 0.f, 0.5f), Tolerance);
}

TEST(Geometry, PointBeyondACornerOfATriangleIsClosestToThatCorner) {
    constexpr glm::vec3 a{0.f, 0.f, 0.f};
    constexpr glm::vec3 b{2.f, 0.f, 0.f};
    constexpr glm::vec3 c{0.f, 0.f, 2.f};
    EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, Math::FindClosestPointOnTriangle({-1.f, 1.f, -1.f}, a, b, c), a, Tolerance);
    EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, Math::FindClosestPointOnTriangle({3.f, 1.f, -1.f}, a, b, c), b, Tolerance);
    EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, Math::FindClosestPointOnTriangle({-1.f, -1.f, 3.f}, a, b, c), c, Tolerance);
}

TEST(Geometry, PointBesideASideOfATriangleIsClosestToThatSide) {
    constexpr glm::vec3 a{0.f, 0.f, 0.f};
    constexpr glm::vec3 b{2.f, 0.f, 0.f};
    constexpr glm::vec3 c{0.f, 0.f, 2.f};
    EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, Math::FindClosestPointOnTriangle({1.f, 1.f, -1.f}, a, b, c), glm::vec3(1.f, 0.f, 0.f), Tolerance);
    EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, Math::FindClosestPointOnTriangle({-1.f, 1.f, 1.f}, a, b, c), glm::vec3(0.f, 0.f, 1.f), Tolerance);
    // The side from b to c.
    EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, Math::FindClosestPointOnTriangle({2.f, 0.f, 2.f}, a, b, c), glm::vec3(1.f, 0.f, 1.f), Tolerance);
}

TEST(Geometry, PointInsideABoxIsNoDistanceFromIt) {
    EXPECT_EQ(Math::FindSquaredDistanceToBox({0.5f, 0.5f, 0.5f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}), 0.f);
    EXPECT_EQ(Math::FindSquaredDistanceToBox({1.f, 0.f, 1.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}), 0.f);
}

TEST(Geometry, PointBesideAFaceOfABoxIsAsFarAsThatFace) {
    EXPECT_NEAR(Math::FindSquaredDistanceToBox({3.f, 0.5f, 0.5f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}), 4.f, Tolerance);
    EXPECT_NEAR(Math::FindSquaredDistanceToBox({0.5f, -2.f, 0.5f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}), 4.f, Tolerance);
}

TEST(Geometry, PointBeyondACornerOfABoxIsAsFarAsThatCorner) {
    EXPECT_NEAR(Math::FindSquaredDistanceToBox({2.f, 3.f, -1.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}), 1.f + 4.f + 1.f, Tolerance);
}

TEST(Geometry, WhatIsDividedByZeroIsZeroAlongThatAxis) {
    EXPECT_EQ(Math::DivideOrZero({6.f, 5.f, -8.f}, {2.f, 0.f, 4.f}), glm::vec3(3.f, 0.f, -2.f));
    EXPECT_EQ(Math::DivideOrZero({0.f, 1.f, 2.f}, glm::vec3{0.f}), glm::vec3{0.f});
}

TEST(Geometry, TheLargestComponentIsFoundWhereverItIs) {
    EXPECT_EQ(Math::FindLargestComponent({3.f, 1.f, 2.f}), 0);
    EXPECT_EQ(Math::FindLargestComponent({1.f, 3.f, 2.f}), 1);
    EXPECT_EQ(Math::FindLargestComponent({1.f, 2.f, 3.f}), 2);
    EXPECT_EQ(Math::FindLargestComponent({-3.f, -1.f, -2.f}), 1) << "with its sign, not by its size";
}

TEST(Geometry, OfComponentsAsLargeTheLastOneIsTheLargest) {
    EXPECT_EQ(Math::FindLargestComponent({1.f, 1.f, 0.f}), 1);
    EXPECT_EQ(Math::FindLargestComponent({1.f, 0.f, 1.f}), 2);
    EXPECT_EQ(Math::FindLargestComponent({0.f, 1.f, 1.f}), 2);
    EXPECT_EQ(Math::FindLargestComponent({1.f, 1.f, 1.f}), 2);
}
