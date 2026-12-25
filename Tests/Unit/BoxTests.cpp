#include "Support/GlmTesting.h"

#include "DataStructures/Box.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>
#include <tuple>
#include <vector>

namespace {

const Box UnitBox{glm::vec3{-1.f}, glm::vec3{1.f}};

}

TEST(Box, DefaultBoxIsEmptyAtTheOrigin) {
    constexpr Box box{};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3{0.f}, 0.f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3{0.f}, 0.f);
}

TEST(Box, FromCenterHalfExtents) {
    const auto box{Box::FromCenterHalfExtents({1.f, 2.f, 3.f}, {0.5f, 1.f, 2.f})};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3(0.5f, 1.f, 1.f), 1e-6f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(1.5f, 3.f, 5.f), 1e-6f);
}

TEST(Box, FromVerticesEnclosesAllOfThem) {
    const std::vector<glm::vec3> vertices{{1.f, -2.f, 3.f}, {-4.f, 5.f, 0.f}, {0.f, 0.f, -6.f}};
    const Box box{vertices};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3(-4.f, -2.f, -6.f), 0.f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(1.f, 5.f, 3.f), 0.f);
}

TEST(Box, FromASingleVertexIsAPoint) {
    const Box box{std::vector{glm::vec3{1.f, 2.f, 3.f}}};
    EXPECT_VEC3_NEAR(box.Min, box.Max, 0.f);
    EXPECT_VEC3_NEAR(box.GetCenter(), glm::vec3(1.f, 2.f, 3.f), 0.f);
}

TEST(Box, CenterExtentAndSize) {
    const Box box{{-1.f, 0.f, 2.f}, {3.f, 1.f, 8.f}};
    EXPECT_VEC3_NEAR(box.GetCenter(), glm::vec3(1.f, 0.5f, 5.f), 1e-6f);
    EXPECT_VEC3_NEAR(box.GetHalfExtents(), glm::vec3(2.f, 0.5f, 3.f), 1e-6f);
    EXPECT_VEC3_NEAR(box.GetSize(), glm::vec3(4.f, 1.f, 6.f), 1e-6f);
}

TEST(Box, VerticesAreTheEightDistinctCorners) {
    std::set<std::tuple<float, float, float>> corners{};
    for (const auto& vertex : UnitBox.GetVertices()) {
        for (int axis{0}; axis < 3; ++axis) {
            EXPECT_EQ(std::abs(vertex[axis]), 1.f);
        }
        corners.emplace(vertex.x, vertex.y, vertex.z);
    }
    EXPECT_EQ(corners.size(), 8u);
}

TEST(Box, IntersectsOverlappingContainedAndTouchingBoxes) {
    EXPECT_TRUE(UnitBox.Intersect(UnitBox));
    EXPECT_TRUE(UnitBox.Intersect(Box{glm::vec3{0.f}, glm::vec3{2.f}}));
    EXPECT_TRUE(UnitBox.Intersect(Box{glm::vec3{-0.1f}, glm::vec3{0.1f}}));
    EXPECT_TRUE(Box(glm::vec3{-0.1f}, glm::vec3{0.1f}).Intersect(UnitBox));
    EXPECT_TRUE(UnitBox.Intersect(Box{{1.f, -1.f, -1.f}, {2.f, 1.f, 1.f}})) << "boxes sharing a face touch";
}

// The boxes must be found disjoint whichever axis separates them, in both directions.
class BoxSeparation : public testing::TestWithParam<glm::vec3> {};

TEST_P(BoxSeparation, BoxesSeparatedOnOneAxisDoNotIntersect) {
    const auto other{Box::FromCenterHalfExtents(GetParam() * 2.5f, glm::vec3{1.f})};
    EXPECT_FALSE(UnitBox.Intersect(other));
    EXPECT_FALSE(other.Intersect(UnitBox));
}

TEST_P(BoxSeparation, BoxesOverlappingOnOneAxisIntersect) {
    const auto other{Box::FromCenterHalfExtents(GetParam() * 1.5f, glm::vec3{1.f})};
    EXPECT_TRUE(UnitBox.Intersect(other));
    EXPECT_TRUE(other.Intersect(UnitBox));
}

TEST_P(BoxSeparation, BoxStickingOutOnOneAxisIsNotContained) {
    EXPECT_FALSE(UnitBox.Contains(Box::FromCenterHalfExtents(GetParam() * 0.6f, glm::vec3{0.5f})));
    EXPECT_TRUE(UnitBox.Contains(Box::FromCenterHalfExtents(GetParam() * 0.4f, glm::vec3{0.5f})));
}

INSTANTIATE_TEST_SUITE_P(AllDirections, BoxSeparation,
                         testing::Values(glm::vec3{1.f, 0.f, 0.f}, glm::vec3{-1.f, 0.f, 0.f},
                                         glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, -1.f, 0.f},
                                         glm::vec3{0.f, 0.f, 1.f}, glm::vec3{0.f, 0.f, -1.f}));

TEST(Box, ContainsWhatSticksOutByRoundingOnly) {
    const float justOutside{std::nextafter(1.f, 2.f)};
    EXPECT_TRUE(UnitBox.Contains(Box{glm::vec3{-justOutside}, glm::vec3{justOutside}}));
    EXPECT_FALSE(UnitBox.Contains(Box{glm::vec3{-1.f}, glm::vec3{1.f, 1.001f, 1.f}}));
    EXPECT_FALSE(UnitBox.Contains(Box{glm::vec3{-1.f, -1.f, -1.001f}, glm::vec3{1.f}}));

    // The tolerance follows the size of the numbers: far from the origin two consecutive floats are further apart.
    const Box farBox{glm::vec3{9999.f}, glm::vec3{10000.f}};
    EXPECT_TRUE(farBox.Contains(Box{glm::vec3{9999.f}, glm::vec3{std::nextafter(10000.f, 20000.f)}}));
    EXPECT_FALSE(farBox.Contains(Box{glm::vec3{9999.f}, glm::vec3{10001.f}}));
}

TEST(Box, ContainsItselfButNotALargerBox) {
    EXPECT_TRUE(UnitBox.Contains(UnitBox));
    EXPECT_FALSE(UnitBox.Contains(Box{glm::vec3{-2.f}, glm::vec3{2.f}}));
    EXPECT_TRUE(Box(glm::vec3{-2.f}, glm::vec3{2.f}).Contains(UnitBox));
}
