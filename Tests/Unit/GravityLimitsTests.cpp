#include "Physics/Particles/GravityLimits.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

using VE::GravityLimits::FindMaxDepenetrationMotion;
using VE::GravityLimits::FindRestitutionThreshold;
using VE::GravityLimits::FindStepSlack;

namespace {

constexpr float Tolerance{1e-6f};

// As strong as 10 m/s^2 down, along no axis.
constexpr glm::vec3 Slanted{6.f, 0.f, -8.f};

}

TEST(GravityLimits, AreWhatTheGravityGivesInTheirSubsteps) {
    for (const auto gravity : {glm::vec3{0.f, -10.f, 0.f}, Slanted}) {
        EXPECT_NEAR(FindMaxDepenetrationMotion(gravity, 0.01f), VE::Particle::DepenetrationSubsteps * 0.001f, Tolerance);
        EXPECT_NEAR(FindRestitutionThreshold(gravity, 0.01f), VE::Particle::RestitutionThresholdSubsteps * 0.1f, Tolerance);
        EXPECT_NEAR(FindStepSlack(gravity, 0.1f), 0.1f, Tolerance);
    }
}

TEST(GravityLimits, AreNothingWithoutGravity) {
    EXPECT_EQ(FindMaxDepenetrationMotion(glm::vec3{0.f}, 0.01f), 0.f);
    EXPECT_EQ(FindRestitutionThreshold(glm::vec3{0.f}, 0.01f), 0.f);
    EXPECT_EQ(FindStepSlack(glm::vec3{0.f}, 0.1f), 0.f);
}
