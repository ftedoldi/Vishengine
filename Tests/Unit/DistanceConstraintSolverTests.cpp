// The constraints alone, without the solver of the particles that uses them.

#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Constraints/DistanceConstraintSolver.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/SubstepParticles.h"

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <vector>

namespace {

constexpr float SubstepSeconds{1.f / 600.f};

struct Particles {
    std::vector<glm::vec3> Positions{};

    std::vector<float> InverseMasses{};

    std::vector<glm::vec3> Corrections{std::vector<glm::vec3>(Positions.size())};

    SubstepParticles View() {
        return {.Positions = Positions, .Corrections = Corrections, .InverseMasses = InverseMasses};
    }
};

}

TEST(DistanceConstraintSolver, SharesTheCorrectionByTheMasses) {
    // 4 m apart, held at 1: 3 m to give back, and the second is three times as heavy.
    Particles particles{.Positions = {{0.f, 0.f, 0.f}, {4.f, 0.f, 0.f}}, .InverseMasses = {3.f, 1.f}};
    DistanceConstraintSolver solver{};
    static_cast<void>(solver.Add(std::vector{DistanceConstraint{.First = 0, .Second = 1, .RestLength = 1.f}}, particles.InverseMasses));
    solver.Solve(particles.View(), SubstepSeconds);
    EXPECT_NEAR(particles.Positions[0].x, 2.25f, 1e-6f);
    EXPECT_NEAR(particles.Positions[1].x, 3.25f, 1e-6f);
    EXPECT_EQ(particles.Corrections[0], particles.Positions[0]);
    EXPECT_NEAR(particles.Corrections[1].x, -0.75f, 1e-6f);
}

TEST(DistanceConstraintSolver, LeavesAFixedParticleWhereItIs) {
    Particles particles{.Positions = {{1.f, 2.f, 3.f}, {1.f, 0.f, 3.f}}, .InverseMasses = {0.f, 1.f}};
    DistanceConstraintSolver solver{};
    static_cast<void>(solver.Add(std::vector{DistanceConstraint{.First = 0, .Second = 1, .RestLength = 1.f}}, particles.InverseMasses));
    solver.Solve(particles.View(), SubstepSeconds);
    EXPECT_EQ(particles.Positions[0], glm::vec3(1.f, 2.f, 3.f));
    EXPECT_EQ(particles.Corrections[0], glm::vec3{0.f});
    EXPECT_NEAR(particles.Positions[1].y, 1.f, 1e-6f);
}

TEST(DistanceConstraintSolver, ARemovedConstraintDoesNothing) {
    Particles particles{.Positions = {{0.f, 0.f, 0.f}, {4.f, 0.f, 0.f}}, .InverseMasses = {1.f, 1.f}};
    DistanceConstraintSolver solver{};
    const auto constraint{solver.Add(std::vector{DistanceConstraint{.First = 0, .Second = 1, .RestLength = 1.f}}, particles.InverseMasses)};
    solver.Remove(constraint);
    solver.Solve(particles.View(), SubstepSeconds);
    EXPECT_EQ(particles.Positions[1], glm::vec3(4.f, 0.f, 0.f));
    EXPECT_EQ(solver.GetConstraints().GetColorCount(), 0u);
}

TEST(SubstepParticles, OnlyAShareOfTheOffsetIsMotion) {
    Particles particles{.Positions = {{0.f, 0.f, 0.f}}, .InverseMasses = {1.f}};
    particles.View().Move(0, {2.f, 0.f, 0.f}, 0.25f);
    EXPECT_EQ(particles.Positions[0], glm::vec3(2.f, 0.f, 0.f));
    EXPECT_EQ(particles.Corrections[0], glm::vec3(0.5f, 0.f, 0.f));
}
