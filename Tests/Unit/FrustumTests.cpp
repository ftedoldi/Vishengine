#include "Coordinates/ProjectionUtils.h"
#include "DataStructures/Box.h"
#include "DataStructures/Plane.h"
#include "Support/GlmTesting.h"

#include "DataStructures/Frustum.h"

#include <gtest/gtest.h>

#include <random>

using FrustumUtils::Intersection;

namespace {

// A frustum shaped like the box [-10, 10]^3: easy to reason about.
Frustum MakeBoxFrustum() {
    Frustum frustum{};
    frustum.Planes = {Plane{{1.f, 0.f, 0.f}, 10.f}, Plane{{-1.f, 0.f, 0.f}, 10.f},
                      Plane{{0.f, 1.f, 0.f}, 10.f}, Plane{{0.f, -1.f, 0.f}, 10.f},
                      Plane{{0.f, 0.f, 1.f}, 10.f}, Plane{{0.f, 0.f, -1.f}, 10.f}};
    return frustum;
}

Box BoxAt(const glm::vec3 center, const float halfWidth = 1.f) {
    return Box::FromCenterHalfExtents(center, glm::vec3{halfWidth});
}

}

TEST(Frustum, BoxFullyInsideIsKept) {
    const auto frustum{MakeBoxFrustum()};
    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt({0.f, 0.f, 0.f}), frustum));
    EXPECT_EQ(FrustumUtils::ClassifyAABB(BoxAt({0.f, 0.f, 0.f}), frustum), Intersection::Inside);
}

TEST(Frustum, BoxEnclosingTheFrustumIsPartial) {
    const auto frustum{MakeBoxFrustum()};
    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt({0.f, 0.f, 0.f}, 100.f), frustum));
    EXPECT_EQ(FrustumUtils::ClassifyAABB(BoxAt({0.f, 0.f, 0.f}, 100.f), frustum), Intersection::Partial);
}

TEST(Frustum, BoxTouchingAPlaneFromOutsideIsKept) {
    const auto frustum{MakeBoxFrustum()};
    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt({11.f, 0.f, 0.f}), frustum));
    EXPECT_EQ(FrustumUtils::ClassifyAABB(BoxAt({11.f, 0.f, 0.f}), frustum), Intersection::Partial);
}

// Every plane must be able to reject a box on its own.
class FrustumPlanes : public testing::TestWithParam<glm::vec3> {};

TEST_P(FrustumPlanes, BoxBeyondThePlaneIsCulled) {
    const auto frustum{MakeBoxFrustum()};
    EXPECT_FALSE(FrustumUtils::IntersectsFrustum(BoxAt(GetParam() * 12.f), frustum));
    EXPECT_EQ(FrustumUtils::ClassifyAABB(BoxAt(GetParam() * 12.f), frustum), Intersection::Outside);
}

TEST_P(FrustumPlanes, BoxCrossingThePlaneIsPartial) {
    const auto frustum{MakeBoxFrustum()};
    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt(GetParam() * 10.f), frustum));
    EXPECT_EQ(FrustumUtils::ClassifyAABB(BoxAt(GetParam() * 10.f), frustum), Intersection::Partial);
}

INSTANTIATE_TEST_SUITE_P(AllPlanes, FrustumPlanes,
                         testing::Values(glm::vec3{1.f, 0.f, 0.f}, glm::vec3{-1.f, 0.f, 0.f},
                                         glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, -1.f, 0.f},
                                         glm::vec3{0.f, 0.f, 1.f}, glm::vec3{0.f, 0.f, -1.f}));

TEST(Frustum, DiagonalPlaneUsesTheCornerClosestToTheInside) {
    // Keeps x + y <= 10; the other planes accept everything.
    Frustum frustum{};
    for (auto& plane : frustum.Planes) {
        plane = Plane{{0.f, 1.f, 0.f}, 1000.f};
    }
    const float inverseSqrt2{1.f / std::sqrt(2.f)};
    frustum.Planes[0] = Plane{{-inverseSqrt2, -inverseSqrt2, 0.f}, 10.f * inverseSqrt2};

    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt({5.5f, 5.5f, 0.f}), frustum)) << "the (4.5, 4.5) corner is inside";
    EXPECT_FALSE(FrustumUtils::IntersectsFrustum(BoxAt({6.5f, 6.5f, 0.f}), frustum)) << "even the (5.5, 5.5) corner is outside";
}

TEST(Frustum, BothTestsAgreeOnWhatIsOutside) {
    const auto frustum{MakeBoxFrustum()};
    std::mt19937 random{1234};
    std::uniform_real_distribution<float> position{-20.f, 20.f};
    std::uniform_real_distribution<float> size{0.01f, 8.f};
    for (int i{0}; i < 2000; ++i) {
        const auto box{BoxAt({position(random), position(random), position(random)}, size(random))};
        const bool isKept{FrustumUtils::IntersectsFrustum(box, frustum)};
        EXPECT_EQ(isKept, FrustumUtils::ClassifyAABB(box, frustum) != Intersection::Outside);
        EXPECT_EQ(isKept, box.Intersect(Box{glm::vec3{-10.f}, glm::vec3{10.f}}));
    }
}

TEST(Frustum, DefaultFrustumRejectsNothing) {
    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt({1000.f, 0.f, 0.f}), Frustum{}));
}

TEST(Frustum, FromAnOrthographicMatrix) {
    // A box: 10 x 6 wide, from 1 to 20 units in front of (100, 0, 0).
    constexpr auto view{glm::translate(glm::mat4{1.f}, glm::vec3{-100.f, 0.f, 0.f})};
    const auto frustum{FrustumUtils::FromMatrix(ProjectionUtils::MakeOrthographic(-5.f, 5.f, -3.f, 3.f, 1.f, 20.f) * view)};
    const Box volume{{95.f, -3.f, -20.f}, {105.f, 3.f, -1.f}};
    std::mt19937 random{77};
    std::uniform_real_distribution<float> x{85.f, 115.f};
    std::uniform_real_distribution<float> y{-8.f, 8.f};
    std::uniform_real_distribution<float> z{-30.f, 10.f};
    int kept{0};
    for (int i{0}; i < 2000; ++i) {
        const auto box{BoxAt({x(random), y(random), z(random)})};
        const bool isKept{FrustumUtils::IntersectsFrustum(box, frustum)};
        EXPECT_EQ(isKept, box.Intersect(volume));
        kept += isKept ? 1 : 0;
    }
    EXPECT_GT(kept, 100);
    EXPECT_LT(kept, 1900);
}

TEST(Frustum, FromAPerspectiveMatrix) {
    const auto frustum{FrustumUtils::FromMatrix(ProjectionUtils::MakePerspective(glm::radians(90.f), 2.f, 1.f, 100.f))};
    // At distance 10 the view spans [-20, 20] x [-10, 10].
    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt({19.f, 0.f, -10.f}, 0.1f), frustum));
    EXPECT_FALSE(FrustumUtils::IntersectsFrustum(BoxAt({21.f, 0.f, -10.f}, 0.1f), frustum));
    EXPECT_TRUE(FrustumUtils::IntersectsFrustum(BoxAt({0.f, 9.f, -10.f}, 0.1f), frustum));
    EXPECT_FALSE(FrustumUtils::IntersectsFrustum(BoxAt({0.f, 11.f, -10.f}, 0.1f), frustum));
}
