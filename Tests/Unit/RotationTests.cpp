#include "Math/Rotation.h"
#include "Support/GlmTesting.h"

#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

namespace {

constexpr float Tolerance{1e-6f};

constexpr glm::vec3 Up{0.f, 1.f, 0.f};

}

TEST(Rotation, TheTurnBringsTheFirstToTheSecond) {
    const auto from{glm::angleAxis(glm::radians(30.f), glm::normalize(glm::vec3{1.f, 2.f, -1.f}))};
    const auto to{glm::angleAxis(glm::radians(-75.f), glm::normalize(glm::vec3{0.f, 1.f, 3.f}))};
    EXPECT_ROTATION_NEAR(Math::FindRelativeRotation(from, to) * from, to, Tolerance);
}

TEST(Rotation, TheTurnIsTheShorterWayAround) {
    const auto from{glm::angleAxis(glm::radians(10.f), Up)};
    const auto to{glm::angleAxis(glm::radians(50.f), Up)};
    // The same rotation as `to`, written as the other quaternion of the two.
    for (const auto end : {to, -to}) {
        const auto turn{Math::FindRelativeRotation(from, end)};
        EXPECT_NEAR(glm::degrees(glm::angle(turn)), 40.f, 1e-3f);
        EXPECT_GE(turn.w, 0.f);
    }
}

TEST(Rotation, BetweenTheSameRotationsThereIsNoTurn) {
    const auto rotation{glm::angleAxis(glm::radians(120.f), Up)};
    const glm::quat none{glm::angleAxis(0.f, Up)};
    EXPECT_ROTATION_NEAR(Math::FindRelativeRotation(rotation, rotation), none, Tolerance);
    EXPECT_ROTATION_NEAR(Math::FindRelativeRotation(rotation, -rotation), none, Tolerance);
}
