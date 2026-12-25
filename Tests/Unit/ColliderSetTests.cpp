// The colliders of a step together: how far they go in it, and the depenetration from all of them.

#include "Support/GlmTesting.h"

#include "DataStructures/Plane.h"
#include "Physics/Colliders/ColliderSet.h"
#include "Physics/Colliders/ColliderTravel.h"
#include "Physics/Colliders/Solid.h"

#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <array>
#include <cmath>

namespace {

constexpr Plane Floor{.Normal = {0.f, 1.f, 0.f}, .Distance = 0.f};

Solid MakeSphere(const glm::vec3 position, const float radius = 0.5f) {
    return {.Shape = SolidSphere{.Radius = radius}, .Position = position};
}

Solid MakeBox(const glm::vec3 position, const glm::vec3 halfExtents, const glm::quat rotation = glm::quat{0.f, 0.f, 0.f, 1.f}) {
    return {.Shape = SolidBox{.HalfExtents = halfExtents}, .Position = position, .Rotation = rotation};
}

}

// ---------------------------------------------------------------------------------------------------------------------
// How far they go
// ---------------------------------------------------------------------------------------------------------------------

TEST(ColliderTravel, StillCollidersGoNowhere) {
    const std::array planes{Floor};
    const std::array solids{MakeSphere({1.f, 2.f, 3.f})};
    const ColliderSet colliders{.Planes = planes, .Solids = solids};
    ColliderTravel travel{};
    EXPECT_FALSE(travel.IsAnyMoving());
    travel.Set(colliders, colliders);
    EXPECT_FALSE(travel.IsAnyMoving());
    EXPECT_EQ(travel.FindFurthest(), 0.f);
    EXPECT_EQ(travel.FindNear(glm::vec3{0.f}, 100.f), 0.f);
}

TEST(ColliderTravel, ASolidCountsOnlyNearWhereItGoes) {
    const std::array starts{MakeSphere({0.f, 0.f, 0.f}), MakeSphere({100.f, 0.f, 0.f})};
    const std::array targets{MakeSphere({2.f, 0.f, 0.f}), MakeSphere({103.f, 0.f, 0.f})};
    ColliderTravel travel{};
    travel.Set({.Solids = starts}, {.Solids = targets});
    EXPECT_TRUE(travel.IsAnyMoving());
    EXPECT_NEAR(travel.FindFurthest(), 3.f, 1e-6f);
    // A meter beside the middle of the way of the first: its radius is half of that.
    EXPECT_NEAR(travel.FindNear({1.f, 1.f, 0.f}, 0.6f), 2.f, 1e-6f);
    EXPECT_EQ(travel.FindNear({1.f, 1.f, 0.f}, 0.4f), 0.f);
}

TEST(ColliderTravel, ABoxThatTurnsGoesAsFarAsItsCornersAndASphereNowhere) {
    const auto turned{glm::angleAxis(0.1f, glm::vec3{0.f, 1.f, 0.f})};
    auto sphere{MakeSphere({10.f, 0.f, 0.f})};
    const std::array starts{MakeBox(glm::vec3{0.f}, {3.f, 0.f, 4.f}), sphere};
    sphere.Rotation = turned;
    const std::array targets{MakeBox(glm::vec3{0.f}, {3.f, 0.f, 4.f}, turned), sphere};
    ColliderTravel travel{};
    travel.Set({.Solids = starts}, {.Solids = targets});
    EXPECT_NEAR(travel.FindFurthest(), 0.1f * 5.f, 1e-4f);
    EXPECT_EQ(travel.FindNear({10.f, 0.f, 0.f}, 0.1f), 0.f);
}

TEST(ColliderTravel, APlaneThatTurnsGoesFurtherAwayFromWhereItTurns) {
    // Around X, at the origin.
    const auto angle{0.1f};
    const std::array starts{Floor};
    const std::array targets{Plane{.Normal = {0.f, std::cos(angle), std::sin(angle)}, .Distance = 0.f}};
    ColliderTravel travel{};
    travel.Set({.Planes = starts}, {.Planes = targets});
    EXPECT_NEAR(travel.FindNear({0.f, 0.f, 0.f}, 0.f), 0.f, 1e-6f);
    EXPECT_NEAR(travel.FindNear({0.f, 0.f, 10.f}, 0.f), 10.f * std::sin(angle), 1e-5f);
    // What reaches 2 m around a point goes as much further as the normal turns.
    EXPECT_NEAR(travel.FindNear({0.f, 0.f, 0.f}, 2.f), 2.f * 2.f * std::sin(angle * 0.5f), 1e-5f);
}

TEST(ColliderTravel, TheCollidersOfAnotherStepReplaceTheOnesBefore) {
    const std::array starts{MakeSphere({0.f, 0.f, 0.f})};
    const std::array targets{MakeSphere({2.f, 0.f, 0.f})};
    ColliderTravel travel{};
    travel.Set({.Solids = starts}, {.Solids = targets});
    travel.Set({.Solids = targets}, {.Solids = targets});
    EXPECT_FALSE(travel.IsAnyMoving());
}

// ---------------------------------------------------------------------------------------------------------------------
// Depenetration
// ---------------------------------------------------------------------------------------------------------------------

TEST(ColliderSet, PointsThatAreOutStayWhereTheyAre) {
    const std::array planes{Floor};
    const std::array points{glm::vec3{0.f, 0.1f, 0.f}, glm::vec3{5.f, 3.f, 0.f}};
    EXPECT_EQ(FindDepenetration({.Planes = planes}, points, 0.1f), glm::vec3(0.f));
    EXPECT_EQ(FindDepenetration({}, points, 0.1f), glm::vec3(0.f));
}

TEST(ColliderSet, TheDeepestPointSaysHowFarAllOfThemGo) {
    const std::array planes{Floor};
    const std::array points{glm::vec3{0.f, -1.f, 0.f}, glm::vec3{1.f, -0.2f, 0.f}, glm::vec3{2.f, 4.f, 0.f}};
    EXPECT_VEC3_NEAR(FindDepenetration({.Planes = planes}, points, 0.1f), glm::vec3(0.f, 1.1f, 0.f), 1e-6f);
}

TEST(ColliderSet, TheDepenetrationFromOneColliderGoesOnOutOfTheNext) {
    // Out of the floor, the point is in a box that stands on it, nearer to its side.
    const std::array planes{Floor};
    const std::array solids{MakeBox({0.f, 1.f, 0.f}, {0.5f, 1.f, 5.f})};
    const std::array points{glm::vec3{0.4f, -0.5f, 0.f}};
    const auto depenetration{FindDepenetration({.Planes = planes, .Solids = solids}, points, 0.2f)};
    EXPECT_VEC3_NEAR(points[0] + depenetration, glm::vec3(0.7f, 0.2f, 0.f), 1e-5f);
}
