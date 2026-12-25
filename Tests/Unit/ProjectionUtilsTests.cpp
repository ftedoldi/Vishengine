#include "Coordinates/ProjectionUtils.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"

#include <glm/glm.hpp>
#include <gtest/gtest.h>

namespace {

float DepthAt(const glm::mat4& projection, const float distance) {
    const auto point{projection * glm::vec4{0.f, 0.f, -distance, 1.f}};
    return point.z / point.w;
}

}

TEST(ProjectionUtils, APerspectiveGoesFromTheNearestDepthToTheFarthest) {
    const auto projection{ProjectionUtils::MakePerspective(glm::radians(60.f), 1.5f, 0.1f, 300.f)};
    EXPECT_NEAR(DepthAt(projection, 0.1f), VE::DepthRange::NearestDepth, 1e-6f);
    EXPECT_NEAR(DepthAt(projection, 300.f), VE::DepthRange::FarthestDepth, 1e-6f);
    EXPECT_GT(DepthAt(projection, 5.f), DepthAt(projection, 6.f)) << "the nearer the larger";
}

TEST(ProjectionUtils, AnOrthographicOneToo) {
    const auto projection{ProjectionUtils::MakeOrthographic(-2.f, 6.f, -1.f, 1.f, -10.f, 30.f)};
    EXPECT_NEAR(DepthAt(projection, -10.f), VE::DepthRange::NearestDepth, 1e-6f);
    EXPECT_NEAR(DepthAt(projection, 10.f), 0.5f, 1e-6f);
    EXPECT_NEAR(DepthAt(projection, 30.f), VE::DepthRange::FarthestDepth, 1e-6f);
    const auto corner{projection * glm::vec4{6.f, 1.f, 0.f, 1.f}};
    EXPECT_NEAR(corner.x, 1.f, 1e-6f);
    EXPECT_NEAR(corner.y, 1.f, 1e-6f);
}

TEST(ProjectionUtils, TheFieldOfViewIsFromTopToBottom) {
    const auto projection{ProjectionUtils::MakePerspective(glm::radians(90.f), 2.f, 0.1f, 100.f)};
    const auto corner{projection * glm::vec4{20.f, 10.f, -10.f, 1.f}};
    EXPECT_NEAR(corner.x / corner.w, 1.f, 1e-5f);
    EXPECT_NEAR(corner.y / corner.w, 1.f, 1e-5f);
}

TEST(ProjectionUtils, FarAwayAMillimeterIsStillADifference) {
    const auto projection{ProjectionUtils::MakePerspective(glm::radians(45.f), 1.f, 0.1f, 300.f)};
    for (const float distance : {1.f, 10.f, 100.f, 250.f}) {
        EXPECT_GT(DepthAt(projection, distance), DepthAt(projection, distance + 0.001f)) << distance;
    }
}
