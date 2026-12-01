#include "Support/GlmTesting.h"

#include "Coordinates/CoordinateUtils.h"

#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <string>

using CoordUtils::GetPitchYaw;
using CoordUtils::MakeRotation;
using CoordUtils::PitchYaw;

TEST(PitchYaw, NoRotationLooksForward) {
    EXPECT_VEC3_NEAR(MakeRotation({}) * glm::vec3(0.f, 0.f, -1.f), glm::vec3(0.f, 0.f, -1.f), 1e-6f);
}

TEST(PitchYaw, PositiveAnglesLookUpAndToTheRight) {
    EXPECT_VEC3_NEAR(MakeRotation({90.f, 0.f}) * glm::vec3(0.f, 0.f, -1.f), glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_VEC3_NEAR(MakeRotation({0.f, 90.f}) * glm::vec3(0.f, 0.f, -1.f), glm::vec3(1.f, 0.f, 0.f), 1e-6f);
}

TEST(PitchYaw, TheRollIsIgnored) {
    const auto rolled{MakeRotation({20.f, 30.f}) * glm::angleAxis(1.f, glm::vec3{0.f, 0.f, 1.f})};
    EXPECT_NEAR(GetPitchYaw(rolled).Pitch, 20.f, 1e-3f);
    EXPECT_NEAR(GetPitchYaw(rolled).Yaw, 30.f, 1e-3f);
}

class PitchYawRoundTrip : public testing::TestWithParam<PitchYaw> {};

TEST_P(PitchYawRoundTrip, GivesTheSameAngles) {
    const auto [pitch, yaw]{GetParam()};
    const auto result{GetPitchYaw(MakeRotation(GetParam()))};
    EXPECT_NEAR(result.Pitch, pitch, 0.05f);
    EXPECT_NEAR(result.Yaw, yaw, 0.05f);
}

// Straight up and down too: the heading is not lost.
INSTANTIATE_TEST_SUITE_P(Angles, PitchYawRoundTrip,
                         testing::Values(PitchYaw{0.f, 0.f}, PitchYaw{30.f, -45.f}, PitchYaw{-60.f, 170.f}, PitchYaw{89.f, 90.f}, PitchYaw{-89.9f, -120.f},
                                         PitchYaw{90.f, 35.f}, PitchYaw{-90.f, -150.f}),
                         [](const auto& info) { return "Case" + std::to_string(info.index); });
