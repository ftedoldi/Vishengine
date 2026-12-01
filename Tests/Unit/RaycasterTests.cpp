#include "Support/GlmTesting.h"

#include "Core/Raycaster.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <random>

namespace {

const Box UnitBox{glm::vec3{-1.f}, glm::vec3{1.f}};

std::optional<float> Intersect(const glm::vec3 origin, const glm::vec3 direction, const Box& box = UnitBox,
                               const float maxDistance = std::numeric_limits<float>::max()) {
    float distance{};
    if (Raycaster::IntersectBox(Ray{origin, direction, maxDistance}, box, distance)) {
        return distance;
    }
    return std::nullopt;
}

}

TEST(Raycaster, DefaultRayLooksForwardWithoutDistanceLimit) {
    const Ray ray{};
    EXPECT_VEC3_NEAR(ray.Direction, glm::vec3(0.f, 0.f, -1.f), 0.f);
    EXPECT_EQ(ray.MaxDistance, std::numeric_limits<float>::max());
    EXPECT_TRUE(RaycastHit{}.Entity == entt::null);
}

class RaycasterDirections : public testing::TestWithParam<glm::vec3> {};

TEST_P(RaycasterDirections, HitsTheFacingSide) {
    const auto distance{Intersect(GetParam() * -5.f, GetParam())};
    ASSERT_TRUE(distance.has_value());
    EXPECT_NEAR(*distance, 4.f, 1e-5f);
}

TEST_P(RaycasterDirections, DoesNotHitABoxBehindTheOrigin) {
    EXPECT_FALSE(Intersect(GetParam() * 5.f, GetParam()).has_value());
}

TEST_P(RaycasterDirections, OriginInsideTheBoxHitsAtZeroDistance) {
    EXPECT_EQ(Intersect(glm::vec3{0.1f}, GetParam()), 0.f);
}

INSTANTIATE_TEST_SUITE_P(AllAxes, RaycasterDirections,
                         testing::Values(glm::vec3{1.f, 0.f, 0.f}, glm::vec3{-1.f, 0.f, 0.f},
                                         glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, -1.f, 0.f},
                                         glm::vec3{0.f, 0.f, 1.f}, glm::vec3{0.f, 0.f, -1.f}));

TEST(Raycaster, MissesWhenPassingBeside) {
    EXPECT_FALSE(Intersect({1.5f, 0.f, 5.f}, {0.f, 0.f, -1.f}).has_value());
    EXPECT_FALSE(Intersect({0.f, -1.5f, 5.f}, {0.f, 0.f, -1.f}).has_value());
}

TEST(Raycaster, GrazingAFaceIsAHit) {
    EXPECT_TRUE(Intersect({1.f, 0.f, 5.f}, {0.f, 0.f, -1.f}).has_value());
}

TEST(Raycaster, DiagonalHitThroughACorner) {
    const auto distance{Intersect(glm::vec3{5.f}, glm::normalize(glm::vec3{-1.f}))};
    ASSERT_TRUE(distance.has_value());
    EXPECT_NEAR(*distance, 4.f * std::sqrt(3.f), 1e-4f);
}

TEST(Raycaster, DiagonalMiss) {
    EXPECT_FALSE(Intersect({5.f, 5.f, 0.f}, glm::normalize(glm::vec3{-1.f, 0.f, 0.f})).has_value());
    EXPECT_FALSE(Intersect({0.f, 3.f, 5.f}, glm::normalize(glm::vec3{0.f, 0.2f, -1.f})).has_value());
}

TEST(Raycaster, RespectsTheMaximumDistance) {
    EXPECT_FALSE(Intersect({0.f, 0.f, 5.f}, {0.f, 0.f, -1.f}, UnitBox, 3.9f).has_value());
    EXPECT_TRUE(Intersect({0.f, 0.f, 5.f}, {0.f, 0.f, -1.f}, UnitBox, 4.1f).has_value());
}

TEST(Raycaster, HitsAFlatBox) {
    const Box plane{{-1.f, 0.f, -1.f}, {1.f, 0.f, 1.f}};
    const auto distance{Intersect({0.f, 3.f, 0.f}, {0.f, -1.f, 0.f}, plane)};
    ASSERT_TRUE(distance.has_value());
    EXPECT_NEAR(*distance, 3.f, 1e-6f);
}

TEST(Raycaster, HitPointLiesOnTheBoxSurface) {
    std::mt19937 random{42};
    std::uniform_real_distribution<float> offset{-8.f, 8.f};
    std::uniform_real_distribution<float> inside{-0.95f, 0.95f};
    for (int i{0}; i < 500; ++i) {
        const glm::vec3 origin{offset(random), offset(random), 5.f};
        const glm::vec3 target{inside(random), inside(random), inside(random)};
        const auto direction{glm::normalize(target - origin)};

        const auto distance{Intersect(origin, direction)};
        ASSERT_TRUE(distance.has_value()) << "the ray points at " << testing::PrintToString(target) << ", inside the box";
        const auto hit{glm::abs(origin + direction * *distance)};
        EXPECT_NEAR(std::max({hit.x, hit.y, hit.z}), 1.f, 1e-4f);
    }
}
