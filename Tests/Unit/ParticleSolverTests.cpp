// The solver against the physics it simulates: falling bodies, rods, springs, momentum.

#include "Support/GlmTesting.h"

#include "Physics/Constraints/ConstraintConstants.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Physics/Colliders/TriangleBvh.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace {

constexpr float Gravity{9.81f};

constexpr float Step{1.f / 60.f};

ParticleSolverSettings WithoutGravity(const uint32_t substeps = 10) { return {.Gravity = glm::vec3{0.f}, .Substeps = substeps}; }

void Simulate(ParticleSolver& solver, const float seconds) {
    for (auto steps{static_cast<int>(std::round(seconds / Step))}; steps > 0; --steps) {
        solver.Step(Step);
    }
}

}

TEST(ParticleSolver, AFreeParticleFallsLikeABody) {
    ParticleSolver solver{};
    const auto particle{solver.AddParticle(glm::vec3{0.f}, 1.f)};
    Simulate(solver, 1.f);
    // y = -g t^2 / 2 and v = -g t: semi-implicit Euler falls a little faster, by g t h / 2 (h: the substep), 8 mm here.
    EXPECT_NEAR(solver.GetPositions()[particle].y, -Gravity / 2.f, 0.01f);
    // Not derived from the positions: as precise as adding up the gravity (it was 6e-3 off when it was).
    EXPECT_NEAR(solver.GetVelocities()[particle].y, -Gravity, 2e-4f);
    EXPECT_EQ(solver.GetPositions()[particle].x, 0.f);
}

TEST(ParticleSolver, AFixedParticleDoesNotMove) {
    ParticleSolver solver{};
    const auto anchor{solver.AddFixedParticle({1.f, 2.f, 3.f})};
    const auto weight{solver.AddParticle({2.f, 2.f, 3.f}, 5.f)};
    solver.AddDistanceConstraint(anchor, weight);
    solver.SetVelocity(anchor, {10.f, 0.f, 0.f});
    Simulate(solver, 2.f);
    EXPECT_EQ(solver.GetPositions()[anchor], glm::vec3(1.f, 2.f, 3.f));
    EXPECT_EQ(solver.GetVelocities()[anchor], glm::vec3{0.f});
}

TEST(ParticleSolver, ARodKeepsItsLength) {
    ParticleSolver solver{};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    // A pendulum let go horizontally.
    const auto bob{solver.AddParticle({1.f, 0.f, 0.f}, 1.f)};
    solver.AddDistanceConstraint(anchor, bob);
    for (int frame{0}; frame < 600; ++frame) {
        solver.Step(Step);
        ASSERT_NEAR(solver.GetDistance(anchor, bob), 1.f, 1e-5f) << "frame " << frame;
    }
}

TEST(ParticleSolver, APendulumNeverRisesAboveWhereItWasLetGo) {
    ParticleSolver solver{};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    const auto bob{solver.AddParticle({1.f, 0.f, 0.f}, 1.f)};
    solver.AddDistanceConstraint(anchor, bob);
    float lowest{0.f};
    for (int frame{0}; frame < 600; ++frame) {
        solver.Step(Step);
        // It would, if the solver added energy: the sign of an unstable simulation, that sooner or later explodes.
        ASSERT_LE(solver.GetPositions()[bob].y, 1e-4f) << "frame " << frame;
        lowest = std::min(lowest, solver.GetPositions()[bob].y);
    }
    EXPECT_NEAR(lowest, -1.f, 1e-3f) << "it swings through the bottom";
}

// The property that makes XPBD better than PBD: the compliance is a physical quantity, so a weight hangs at the same extension of its
// spring, m g compliance, whatever the substeps and the length of the step. With PBD the stiffness depends on how many times the
// constraints are solved.
class HangingWeight : public testing::TestWithParam<std::pair<uint32_t, float>> {};

TEST_P(HangingWeight, StaysWhereItsSpringHoldsIt) {
    const auto [substeps, step]{GetParam()};
    constexpr float mass{2.f};
    constexpr float compliance{0.001f};
    constexpr float extension{mass * Gravity * compliance};

    ParticleSolver solver{{.Substeps = substeps}};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    const auto weight{solver.AddParticle({0.f, -(1.f + extension), 0.f}, mass)};
    solver.AddDistanceConstraint({.First = anchor, .Second = weight, .RestLength = 1.f, .Compliance = compliance});
    for (int i{0}; i < 100; ++i) {
        solver.Step(step);
    }
    EXPECT_NEAR(solver.GetPositions()[weight].y, -(1.f + extension), 1e-5f);
    EXPECT_NEAR(solver.GetVelocities()[weight].y, 0.f, 1e-3f);
}

INSTANTIATE_TEST_SUITE_P(SubstepsAndSteps, HangingWeight,
                         testing::Values(std::pair{1u, Step}, std::pair{4u, Step}, std::pair{20u, Step}, std::pair{10u, 1.f / 240.f},
                                         std::pair{10u, 1.f / 30.f}));

TEST(ParticleSolver, ASpringOscillatesWithItsPeriod) {
    // Period of a mass on a spring: 2 pi sqrt(m / k), and k = 1 / compliance.
    constexpr float mass{1.f};
    constexpr float compliance{0.01f};
    const float period{2.f * glm::pi<float>() * std::sqrt(mass * compliance)};

    ParticleSolver solver{WithoutGravity()};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    const auto weight{solver.AddParticle({1.1f, 0.f, 0.f}, mass)};
    solver.AddDistanceConstraint({.First = anchor, .Second = weight, .RestLength = 1.f, .Compliance = compliance});

    // The times at which it is farthest: where the velocity turns from outwards to inwards.
    std::vector<float> farthest{};
    float previousVelocity{0.f};
    for (int frame{1}; frame <= 600; ++frame) {
        solver.Step(Step);
        const auto velocity{solver.GetVelocities()[weight].x};
        if (previousVelocity > 0.f && velocity <= 0.f) {
            farthest.push_back(static_cast<float>(frame) * Step);
        }
        previousVelocity = velocity;
    }
    ASSERT_GE(farthest.size(), 10u);
    const auto measured{(farthest.back() - farthest.front()) / static_cast<float>(farthest.size() - 1)};
    EXPECT_NEAR(measured, period, period * 0.02f);
    EXPECT_GT(solver.GetPositions()[weight].x, 1.05f - 0.1f) << "it keeps swinging, it is not damped away";
}

TEST(ParticleSolver, ARopeHangsWithItsLength) {
    ParticleSolver solver{{.Substeps = 20}};
    std::vector<uint32_t> rope{solver.AddFixedParticle(glm::vec3{0.f})};
    // Ten segments of 10 cm, let go horizontally.
    for (int i{1}; i <= 10; ++i) {
        rope.push_back(solver.AddParticle({0.1f * static_cast<float>(i), 0.f, 0.f}, 0.1f));
        solver.AddDistanceConstraint(rope[rope.size() - 2], rope.back());
    }
    for (int frame{0}; frame < 300; ++frame) {
        solver.Step(Step);
        for (std::size_t i{1}; i < rope.size(); ++i) {
            // Solved one after the other, the segments are not exact: they must stay close.
            ASSERT_NEAR(solver.GetDistance(rope[i - 1], rope[i]), 0.1f, 0.005f) << "frame " << frame << ", segment " << i;
        }
    }
    EXPECT_LT(solver.GetPositions()[rope.back()].y, -0.5f) << "it fell";
}

TEST(ParticleSolver, ConstraintsDoNotChangeTheMomentum) {
    // Internal forces: what one particle gets, the other loses, also with different masses.
    ParticleSolver solver{WithoutGravity()};
    const auto light{solver.AddParticle({0.f, 0.f, 0.f}, 1.f)};
    const auto heavy{solver.AddParticle({1.f, 0.f, 0.f}, 3.f)};
    solver.AddDistanceConstraint(light, heavy);
    solver.SetVelocity(light, {0.f, 2.f, 0.f});
    solver.SetVelocity(heavy, {1.f, 0.f, -1.f});
    const auto momentum{[&] { return solver.GetVelocities()[light] * 1.f + solver.GetVelocities()[heavy] * 3.f; }};
    const auto before{momentum()};
    Simulate(solver, 3.f);
    // It drifted by 3e-3 when the velocities were derived from the positions.
    EXPECT_VEC3_NEAR(momentum(), before, 1e-4f);
    EXPECT_NEAR(solver.GetDistance(light, heavy), 1.f, 1e-4f) << "and they spin around each other";
}

TEST(ParticleSolver, TheLighterParticleIsMovedMore) {
    ParticleSolver solver{WithoutGravity(1)};
    const auto light{solver.AddParticle({0.f, 0.f, 0.f}, 1.f)};
    const auto heavy{solver.AddParticle({2.f, 0.f, 0.f}, 4.f)};
    // A rod of 1 m stretched to 2 m: in one step it is satisfied, and the center of mass does not move.
    solver.AddDistanceConstraint({.First = light, .Second = heavy, .RestLength = 1.f});
    solver.Step(Step);
    EXPECT_NEAR(solver.GetPositions()[light].x, 0.8f, 1e-5f);
    EXPECT_NEAR(solver.GetPositions()[heavy].x, 1.8f, 1e-5f);
}

TEST(ParticleSolver, ASofterSpringStretchesMore) {
    const auto extensionWith{[](const float compliance) {
        ParticleSolver solver{};
        const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
        const auto weight{solver.AddParticle({0.f, -1.f, 0.f}, 1.f)};
        solver.AddDistanceConstraint(anchor, weight, compliance);
        // Let it settle: the average over a few periods.
        float sum{0.f};
        for (int frame{0}; frame < 600; ++frame) {
            solver.Step(Step);
            sum += solver.GetDistance(anchor, weight) - 1.f;
        }
        return sum / 600.f;
    }};
    EXPECT_NEAR(extensionWith(0.001f), Gravity * 0.001f, 0.002f);
    EXPECT_NEAR(extensionWith(0.01f), Gravity * 0.01f, 0.01f);
}

TEST(ParticleSolver, ParticlesInTheSamePlaceAreLeftAlone) {
    ParticleSolver solver{WithoutGravity()};
    const auto first{solver.AddParticle(glm::vec3{1.f}, 1.f)};
    const auto second{solver.AddParticle(glm::vec3{1.f}, 1.f)};
    solver.AddDistanceConstraint({.First = first, .Second = second, .RestLength = 1.f});
    solver.Step(Step);
    // No direction to push them along: nothing, rather than not-a-number.
    EXPECT_EQ(solver.GetPositions()[first], glm::vec3{1.f});
    EXPECT_EQ(solver.GetPositions()[second], glm::vec3{1.f});
}

TEST(ParticleSolver, TheSameStartGivesTheSameMotion) {
    const auto simulate{[] {
        ParticleSolver solver{};
        auto previous{solver.AddFixedParticle(glm::vec3{0.f})};
        for (int i{1}; i <= 20; ++i) {
            const auto next{solver.AddParticle({0.1f * static_cast<float>(i), 0.f, 0.05f * static_cast<float>(i % 3)}, 1.f)};
            solver.AddDistanceConstraint(previous, next, 0.0001f);
            previous = next;
        }
        Simulate(solver, 2.f);
        return std::vector<glm::vec3>{solver.GetPositions().begin(), solver.GetPositions().end()};
    }};
    EXPECT_EQ(simulate(), simulate());
}

TEST(ParticleSolver, NoTimeNoMotion) {
    ParticleSolver solver{};
    const auto particle{solver.AddParticle(glm::vec3{0.f}, 1.f)};
    solver.Step(0.f);
    solver.SetSettings({.Substeps = 0});
    solver.Step(Step);
    EXPECT_EQ(solver.GetPositions()[particle], glm::vec3{0.f});
}

TEST(ParticleSolver, TheParticlesOfAnObjectAreContiguous) {
    ParticleSolver solver{};
    const std::vector<glm::vec3> positions{glm::vec3{0.f}, glm::vec3{1.f}, glm::vec3{2.f}};
    const std::vector<float> inverseMasses{0.f, 1.f, 1.f};
    const auto first{solver.AddParticles(positions, inverseMasses)};
    const auto second{solver.AddParticles(positions, inverseMasses)};
    EXPECT_EQ(first.Count, 3u);
    EXPECT_EQ(second.First, first.First + 3);
    for (uint32_t i{0}; i < 3; ++i) {
        EXPECT_EQ(solver.GetPositions()[second.First + i], positions[i]);
    }
}

TEST(ParticleSolver, ARemovedObjectGivesItsPlaceToTheNextOne) {
    ParticleSolver solver{};
    const std::vector<glm::vec3> positions{glm::vec3{0.f}, {1.f, 0.f, 0.f}};
    const std::vector<float> inverseMasses{0.f, 1.f};
    const auto removed{solver.AddParticles(positions, inverseMasses)};
    const auto removedConstraints{solver.AddDistanceConstraints(std::vector{DistanceConstraint{removed.First, removed.First + 1, 1.f}})};
    const auto kept{solver.AddParticles(positions, inverseMasses)};
    solver.AddDistanceConstraint(kept.First, kept.First + 1);
    solver.Step(Step);
    const auto keptPosition{solver.GetPositions()[kept.First + 1]};

    solver.RemoveDistanceConstraints(removedConstraints);
    solver.RemoveParticles(removed);
    const auto next{solver.AddParticles(positions, inverseMasses)};
    EXPECT_EQ(next.First, removed.First);
    EXPECT_EQ(solver.GetPositions()[kept.First + 1], keptPosition) << "the others are not moved";
    EXPECT_EQ(solver.AddDistanceConstraints(std::vector{DistanceConstraint{next.First, next.First + 1, 1.f}}).First, removedConstraints.First);
}

TEST(ParticleSolver, RemovedParticlesStayStillAndRemovedConstraintsDoNothing) {
    ParticleSolver solver{};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    const auto bob{solver.AddParticle({0.f, -1.f, 0.f}, 1.f)};
    const auto rod{solver.AddDistanceConstraint(anchor, bob)};
    solver.RemoveDistanceConstraints({rod, 1});
    Simulate(solver, 1.f);
    EXPECT_LT(solver.GetPositions()[bob].y, -5.f) << "it falls, without its rod";

    const auto position{solver.GetPositions()[bob]};
    solver.RemoveParticles({bob, 1});
    Simulate(solver, 1.f);
    EXPECT_EQ(solver.GetPositions()[bob], position);
    EXPECT_EQ(solver.GetVelocities()[bob], glm::vec3{0.f});
}

TEST(ParticleSolver, GrowingKeepsTheMotion) {
    ParticleSolver solver{};
    const auto first{solver.AddParticle(glm::vec3{0.f}, 1.f)};
    solver.SetVelocity(first, {1.f, 0.f, 0.f});
    solver.Step(Step);
    const auto position{solver.GetPositions()[first]};
    const auto velocity{solver.GetVelocities()[first]};
    for (int i{0}; i < 100; ++i) {
        static_cast<void>(solver.AddParticle(glm::vec3{static_cast<float>(i)}, 1.f));
    }
    EXPECT_GE(solver.GetParticleCount(), 101u);
    EXPECT_EQ(solver.GetPositions()[first], position);
    EXPECT_EQ(solver.GetVelocities()[first], velocity);
}

TEST(ParticleSolver, AFixedParticleCanBeMoved) {
    ParticleSolver solver{};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    const auto bob{solver.AddParticle({0.f, -1.f, 0.f}, 1.f)};
    solver.AddDistanceConstraint(anchor, bob);
    solver.SetPosition(anchor, {0.f, 0.5f, 0.f});
    solver.Step(Step);
    EXPECT_EQ(solver.GetPositions()[anchor], glm::vec3(0.f, 0.5f, 0.f)) << "still fixed, where it was put";
    EXPECT_NEAR(solver.GetDistance(anchor, bob), 1.f, 1e-5f) << "the rod pulled the bob up";
}

TEST(ParticleSolver, AFixedParticleMovedDuringAStepPullsAtItsVelocity) {
    const auto bobVelocity{[](const bool isGradual) {
        ParticleSolver solver{WithoutGravity()};
        const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
        const auto bob{solver.AddParticle({0.f, -1.f, 0.f}, 1.f)};
        solver.AddDistanceConstraint(anchor, bob);
        // 10 cm up in a step: 6 m/s.
        if (isGradual) {
            solver.MoveFixedParticle(anchor, {0.f, 0.1f, 0.f});
        } else {
            solver.SetPosition(anchor, {0.f, 0.1f, 0.f});
        }
        solver.Step(Step);
        EXPECT_EQ(solver.GetPositions()[anchor], glm::vec3(0.f, 0.1f, 0.f));
        return solver.GetVelocities()[bob].y;
    }};
    // Carried along: it goes on at the velocity of the anchor.
    EXPECT_NEAR(bobVelocity(true), 0.1f / Step, 0.06f);
    // Jerked in the first substep, then stopped by the rod: none of the motion.
    EXPECT_NEAR(bobVelocity(false), 0.f, 0.06f);
}

TEST(ParticleSolver, WhatTakesThePlaceOfAFixedParticleThatWasSentSomewhereStaysWhereItIsPut) {
    ParticleSolver solver{WithoutGravity()};
    const auto before{solver.AddFixedParticle(glm::vec3{0.f})};
    const auto removed{solver.AddFixedParticle({1.f, 0.f, 0.f})};
    const auto after{solver.AddFixedParticle({2.f, 0.f, 0.f})};
    for (const auto anchor : {before, removed, after}) {
        solver.MoveFixedParticle(anchor, solver.GetPositions()[anchor] + glm::vec3{0.f, 5.f, 0.f});
    }
    solver.RemoveParticles({.First = removed, .Count = 1});
    const auto next{solver.AddParticle({1.f, 0.f, 3.f}, 1.f)};
    ASSERT_EQ(next, removed);
    solver.Step(Step);
    EXPECT_EQ(solver.GetPositions()[next], glm::vec3(1.f, 0.f, 3.f));
    EXPECT_EQ(solver.GetPositions()[before], glm::vec3(0.f, 5.f, 0.f)) << "the others still go";
    EXPECT_EQ(solver.GetPositions()[after], glm::vec3(2.f, 5.f, 0.f)) << "the others still go";
}

TEST(ParticleSolver, AfterAStepThatMovesNothingAFixedParticleHasToBeSentAgain) {
    ParticleSolver solver{WithoutGravity(0)};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    solver.MoveFixedParticle(anchor, {1.f, 0.f, 0.f});
    solver.Step(Step);
    solver.SetSettings(WithoutGravity());
    solver.Step(Step);
    EXPECT_EQ(solver.GetPositions()[anchor], glm::vec3{0.f}) << "without substeps";

    solver.MoveFixedParticle(anchor, {2.f, 0.f, 0.f});
    solver.Step(0.f);
    solver.Step(Step);
    EXPECT_EQ(solver.GetPositions()[anchor], glm::vec3{0.f}) << "without time";

    solver.MoveFixedParticle(anchor, {3.f, 0.f, 0.f});
    solver.Step(Step);
    EXPECT_EQ(solver.GetPositions()[anchor], glm::vec3(3.f, 0.f, 0.f));
}

TEST(ParticleSolver, TranslatingKeepsTheMotion) {
    const auto simulate{[](const glm::vec3 offset) {
        ParticleSolver solver{};
        const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
        const auto bob{solver.AddParticle({1.f, 0.f, 0.f}, 1.f)};
        solver.AddDistanceConstraint(anchor, bob);
        Simulate(solver, 0.5f);
        solver.Translate(offset);
        Simulate(solver, 0.5f);
        return solver.GetPositions()[bob] - solver.GetPositions()[anchor];
    }};
    EXPECT_VEC3_NEAR(simulate({3.f, -2.f, 5.f}), simulate(glm::vec3{0.f}), 1e-4f);
}

TEST(ParticleSolver, TranslatingMovesWhereTheFixedParticlesAreSent) {
    const auto bobVelocity{[](const glm::vec3 offset) {
        ParticleSolver solver{WithoutGravity()};
        const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
        const auto bob{solver.AddParticle({0.f, 1.f, 0.f}, 1.f)};
        solver.AddDistanceConstraint(anchor, bob);
        solver.MoveFixedParticle(anchor, {0.f, 0.1f, 0.f});
        solver.Translate(offset);
        solver.Step(Step);
        EXPECT_VEC3_NEAR(solver.GetPositions()[anchor], offset + glm::vec3(0.f, 0.1f, 0.f), 1e-5f);
        return solver.GetVelocities()[bob];
    }};
    // Pushed as if nothing had been translated: the anchor also leaves from the right place.
    EXPECT_VEC3_NEAR(bobVelocity({3.f, -2.f, 5.f}), bobVelocity(glm::vec3{0.f}), 1e-2f);
}

// The positions are floats: the farther from the origin, the larger their smallest step. In a substep a slow particle moves by
// little, and far enough it would not move at all. Measured, for 10 cm/s in 10 seconds, against 1 m: 0.99995 m at the origin, 1.007 at
// 100 m, 1.099 at 1 km, 0 at 10 km. This is the area the solver promises.
TEST(ParticleSolver, ASlowParticleMovesRightWithinAHundredMetersOfTheOrigin) {
    ParticleSolver solver{WithoutGravity()};
    const auto particle{solver.AddParticle({100.f, 0.f, 0.f}, 1.f)};
    solver.SetVelocity(particle, {0.1f, 0.f, 0.f});
    Simulate(solver, 10.f);
    EXPECT_NEAR(solver.GetPositions()[particle].x - 100.f, 1.f, 0.01f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Contacts
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The floor: y = 0, facing up.
constexpr Plane Floor{.Normal = {0.f, 1.f, 0.f}, .Distance = 0.f};

}

TEST(ParticleSolver, TwoOverlappingSpheresArePushedApart) {
    ParticleSolver solver{WithoutGravity()};
    const auto light{solver.AddParticle({0.f, 0.f, 0.f}, 1.f, 0.5f)};
    const auto heavy{solver.AddParticle({0.6f, 0.f, 0.f}, 3.f, 0.5f)};
    solver.Step(Step);
    EXPECT_NEAR(solver.GetDistance(light, heavy), 1.f, 1e-5f);
    // Weighed by their masses: the center of mass stays.
    EXPECT_NEAR(solver.GetPositions()[light].x * 1.f + solver.GetPositions()[heavy].x * 3.f, 0.6f * 3.f, 1e-5f);
    // Without the pass on the velocities, 40 cm of overlap in a substep of 1/600 s: 240 m/s apart.
    EXPECT_VEC3_NEAR(solver.GetVelocities()[light], glm::vec3{0.f}, 1e-4f);
    EXPECT_VEC3_NEAR(solver.GetVelocities()[heavy], glm::vec3{0.f}, 1e-4f);
}

// After an impact at speed v, a ball goes back up at e v: to e^2 of the height it fell from.
class Bounce : public testing::TestWithParam<float> {};

TEST_P(Bounce, ABallRisesAgainByTheSquareOfTheRestitution) {
    const auto restitution{GetParam()};
    ParticleSolver solver{{.Restitution = restitution}};
    solver.SetPlanes(std::vector{Floor});
    // Its bottom 1 m above the floor.
    const auto ball{solver.AddParticle({0.f, 1.1f, 0.f}, 1.f, 0.1f)};
    auto hasBounced{false};
    auto highestAfter{0.f};
    for (int frame{0}; frame < 120; ++frame) {
        solver.Step(Step);
        const auto velocity{solver.GetVelocities()[ball].y};
        hasBounced = hasBounced || velocity > 0.f;
        if (hasBounced) {
            highestAfter = std::max(highestAfter, solver.GetPositions()[ball].y - 0.1f);
        }
    }
    EXPECT_NEAR(highestAfter, restitution * restitution, 0.03f);
}

INSTANTIATE_TEST_SUITE_P(Restitutions, Bounce, testing::Values(0.f, 0.5f, 0.8f, 1.f));

TEST(ParticleSolver, ASphereRestsOnAPlane) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto ball{solver.AddParticle({0.f, 1.f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 3.f);
    EXPECT_NEAR(solver.GetPositions()[ball].y, 0.1f, 1e-4f);
    EXPECT_NEAR(glm::length(solver.GetVelocities()[ball]), 0.f, 1e-3f) << "at rest, not jittering";
}

TEST(ParticleSolver, ASphereDoesNotGoThroughAPlaneAtAnySpeed) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto ball{solver.AddParticle({0.f, 1.f, 0.f}, 1.f, 0.1f)};
    solver.SetVelocity(ball, {0.f, -500.f, 0.f});
    for (int frame{0}; frame < 60; ++frame) {
        solver.Step(Step);
        ASSERT_GE(solver.GetPositions()[ball].y, 0.1f - 1e-4f) << "frame " << frame;
    }
}

TEST(ParticleSolver, AFastSphereDoesNotPassThroughAnother) {
    ParticleSolver solver{WithoutGravity()};
    const auto wall{solver.AddFixedParticle({1.f, 0.f, 0.f}, 0.05f)};
    const auto bullet{solver.AddParticle({0.f, 0.f, 0.f}, 1.f, 0.05f)};
    // 30 m/s: 50 cm in a step, five times its size; the contacts are looked for with the distance it can go.
    solver.SetVelocity(bullet, {30.f, 0.f, 0.f});
    for (int frame{0}; frame < 30; ++frame) {
        solver.Step(Step);
        ASSERT_LT(solver.GetPositions()[bullet].x, solver.GetPositions()[wall].x) << "frame " << frame;
        ASSERT_GE(solver.GetDistance(wall, bullet), 0.1f - 1e-4f) << "frame " << frame;
    }
}

TEST(ParticleSolver, AHeadOnCollisionKeepsTheMomentum) {
    ParticleSolver solver{WithoutGravity()};
    const auto left{solver.AddParticle({-1.f, 0.f, 0.f}, 1.f, 0.2f)};
    const auto right{solver.AddParticle({1.f, 0.05f, 0.f}, 2.f, 0.2f)};
    solver.SetVelocity(left, {3.f, 0.f, 0.f});
    solver.SetVelocity(right, {-1.f, 0.f, 0.f});
    const auto momentum{[&] { return solver.GetVelocities()[left] * 1.f + solver.GetVelocities()[right] * 2.f; }};
    const auto before{momentum()};
    for (int frame{0}; frame < 120; ++frame) {
        solver.Step(Step);
        ASSERT_GE(solver.GetDistance(left, right), 0.4f - 1e-4f) << "frame " << frame;
    }
    EXPECT_VEC3_NEAR(momentum(), before, 1e-4f);
}

TEST(ParticleSolver, APileOfSpheresDoesNotSinkIntoItselfNorIntoTheFloor) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    constexpr float radius{0.1f};
    std::vector<glm::vec3> positions{};
    for (int x{0}; x < 5; ++x) {
        for (int y{0}; y < 5; ++y) {
            for (int z{0}; z < 5; ++z) {
                positions.emplace_back(static_cast<float>(x) * 0.21f, 0.5f + static_cast<float>(y) * 0.21f, static_cast<float>(z) * 0.21f);
            }
        }
    }
    const auto pile{solver.AddParticles(positions, std::vector<float>(positions.size(), 10.f), {.Radius = radius, .WithEachOther = true})};
    Simulate(solver, 3.f);

    const auto all{solver.GetPositions().subspan(pile.First, pile.Count)};
    for (auto i{0uz}; i < all.size(); ++i) {
        ASSERT_GE(all[i].y, radius - 1e-3f) << "particle " << i << " is in the floor";
        for (auto j{i + 1}; j < all.size(); ++j) {
            // Solved one after the other, the contacts of a pile are not exact: they must stay close.
            ASSERT_GE(glm::distance(all[i], all[j]), 2.f * radius * 0.97f) << i << " and " << j;
        }
    }
}

TEST(ParticleSolver, TheParticlesOfARopeDoNotCollideWithEachOther) {
    ParticleSolver solver{WithoutGravity()};
    // Thicker than its segments are long: the spheres of neighbours overlap.
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.1f, 0.f, 0.f}, glm::vec3{0.2f, 0.f, 0.f}};
    const auto rope{solver.AddParticles(positions, std::vector<float>(3, 1.f), {.Radius = 0.1f})};
    solver.Step(Step);
    for (uint32_t i{0}; i < 3; ++i) {
        EXPECT_EQ(solver.GetPositions()[rope.First + i], positions[i]);
    }
    EXPECT_EQ(solver.GetContactPairCount(), 0u);
}

TEST(ParticleSolver, TwoRopesCollideWithEachOther) {
    ParticleSolver solver{WithoutGravity()};
    const std::vector first{glm::vec3{0.f}, glm::vec3{0.1f, 0.f, 0.f}};
    const std::vector second{glm::vec3{0.f, 0.15f, 0.f}, glm::vec3{0.1f, 0.15f, 0.f}};
    const auto a{solver.AddParticles(first, std::vector<float>(2, 1.f), {.Radius = 0.1f})};
    const auto b{solver.AddParticles(second, std::vector<float>(2, 1.f), {.Radius = 0.1f})};
    solver.Step(Step);
    EXPECT_NEAR(solver.GetDistance(a.First, b.First), 0.2f, 1e-4f);
}

TEST(ParticleSolver, OnlyTheParticlesNearEachOtherAreCheckedForContacts) {
    ParticleSolver solver{WithoutGravity()};
    // A hundred particles, 10 m apart from each other: no pairs to check.
    for (int i{0}; i < 100; ++i) {
        static_cast<void>(solver.AddParticle({static_cast<float>(i) * 10.f, 0.f, 0.f}, 1.f, 0.1f));
    }
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), 0u);
    static_cast<void>(solver.AddParticle({0.15f, 0.f, 0.f}, 1.f, 0.1f));
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), 1u);
}

TEST(ParticleSolver, RemovedParticlesDoNotCollide) {
    ParticleSolver solver{WithoutGravity()};
    const auto kept{solver.AddParticle({0.f, 0.f, 0.f}, 1.f, 0.5f)};
    const auto removed{solver.AddParticle({0.6f, 0.f, 0.f}, 1.f, 0.5f)};
    solver.RemoveParticles({removed, 1});
    solver.Step(Step);
    EXPECT_EQ(solver.GetPositions()[kept], glm::vec3{0.f});
    EXPECT_EQ(solver.GetRadii()[removed], 0.f);
}

TEST(ParticleSolver, ContactsNeverAddEnergy) {
    // A pile that is not in order, so that the impacts push sideways too. Energy only leaves through the impacts that do not bounce: if it
    // grew, the contacts would be pushing harder than they are pushed, and the pile would sooner or later explode.
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    std::mt19937 random{11};
    std::uniform_real_distribution<float> jitter{-0.02f, 0.02f};
    std::vector<glm::vec3> positions{};
    for (int x{0}; x < 6; ++x) {
        for (int y{0}; y < 6; ++y) {
            for (int z{0}; z < 6; ++z) {
                positions.emplace_back(static_cast<float>(x) * 0.22f + jitter(random), 1.f + static_cast<float>(y) * 0.22f, static_cast<float>(z) * 0.22f + jitter(random));
            }
        }
    }
    constexpr float mass{0.05f};
    const auto pile{solver.AddParticles(positions, std::vector<float>(positions.size(), 1.f / mass), {.Radius = 0.1f, .WithEachOther = true})};
    const auto energy{[&] {
        auto total{0.f};
        for (auto i{pile.First}; i < pile.First + pile.Count; ++i) {
            const auto velocity{solver.GetVelocities()[i]};
            total += mass * (0.5f * glm::dot(velocity, velocity) + 9.81f * solver.GetPositions()[i].y);
        }
        return total;
    }};
    const auto start{energy()};
    for (int frame{0}; frame < 240; ++frame) {
        solver.Step(Step);
        ASSERT_LE(energy(), start * 1.001f) << "frame " << frame;
    }
    EXPECT_LT(energy(), start * 0.5f) << "the impacts took energy away";
}

// ---------------------------------------------------------------------------------------------------------------------
// Which pairs are checked, and what leaving an overlap does
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr float BlockRadius{0.1f};

constexpr float BlockMass{0.05f};

// A block of spheres around center: sphere (x, y, z) is the one at x * counts.y * counts.z + y * counts.z + z.
ParticleRange AddBlock(ParticleSolver& solver, const glm::vec3 center, const glm::uvec3 counts, const float spacing = 0.22f) {
    std::vector<glm::vec3> positions{};
    for (uint32_t x{0}; x < counts.x; ++x) {
        for (uint32_t y{0}; y < counts.y; ++y) {
            for (uint32_t z{0}; z < counts.z; ++z) {
                positions.push_back(center + (glm::vec3{x, y, z} - (glm::vec3{counts} - 1.f) * 0.5f) * spacing);
            }
        }
    }
    return solver.AddParticles(positions, std::vector<float>(positions.size(), 1.f / BlockMass), {.Radius = BlockRadius, .WithEachOther = true});
}

void SetVelocities(ParticleSolver& solver, const ParticleRange range, const glm::vec3 velocity) {
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        solver.SetVelocity(i, velocity);
    }
}

float FastestUp(const ParticleSolver& solver, const ParticleRange range) {
    auto fastest{0.f};
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        fastest = std::max(fastest, solver.GetVelocities()[i].y);
    }
    return fastest;
}

float FastestSpeed(const ParticleSolver& solver, const ParticleRange range) {
    auto fastest{0.f};
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        fastest = std::max(fastest, glm::length(solver.GetVelocities()[i]));
    }
    return fastest;
}

// The distance between the two spheres of the range that are the closest.
float ClosestTwo(const ParticleSolver& solver, const ParticleRange range) {
    auto closest{1e9f};
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        for (auto j{i + 1}; j < range.First + range.Count; ++j) {
            closest = std::min(closest, glm::distance(solver.GetPositions()[i], solver.GetPositions()[j]));
        }
    }
    return closest;
}

}

TEST(ParticleSolver, ABlockThatFallsTogetherHasNoMorePairsToCheckAsItGetsFaster) {
    ParticleSolver solver{};
    // 2 mm apart: each sphere is checked against the 6 next to it, and touches none.
    const auto block{AddBlock(solver, glm::vec3{0.f}, {4, 4, 4}, 0.202f)};
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), 3u * 3u * 4u * 4u);
    // 49 m/s after 5 seconds, 82 cm in a step: more than the block is wide. Nothing has changed for the spheres, which fall together.
    Simulate(solver, 5.f);
    ASSERT_LT(solver.GetVelocities()[block.First].y, -45.f);
    EXPECT_EQ(solver.GetContactPairCount(), 3u * 3u * 4u * 4u) << "of the " << 64 * 63 / 2 << " there are";
}

TEST(ParticleSolver, AFastParticleIsCheckedOnlyAgainstWhatIsOnItsWay) {
    ParticleSolver solver{WithoutGravity()};
    // 216 still spheres, 10 cm from each other: from -0.75 to 0.75 along each axis.
    static_cast<void>(AddBlock(solver, glm::vec3{0.f}, {6, 6, 6}, 0.3f));
    // 2 m in a step, 3 m above them.
    const auto above{solver.AddParticle({-1.9f, 3.f, 0.15f}, BlockMass, BlockRadius)};
    solver.SetVelocity(above, {120.f, 0.f, 0.f});
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), 0u);

    // And along one of their rows, from x = -1.9 to 0.1: through the spheres at -0.75, -0.45, -0.15, and up to the one at 0.15.
    const auto through{solver.AddParticle({-1.9f, 0.15f, 0.15f}, BlockMass, BlockRadius)};
    solver.SetVelocity(through, {120.f, 0.f, 0.f});
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), 4u) << "of the " << 218 * 217 / 2 << " there are";
}

TEST(ParticleSolver, AColumnThatLandsFastDoesNotGoThroughItself) {
    // The floor stops the first sphere, which stops the one behind it, and so on up the column: all in the same step, at whose
    // beginning none of them was going to meet another, since they were falling together.
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto column{AddBlock(solver, {0.f, 3.f, 0.f}, {1, 8, 1})};
    // 33 cm in a step: more than a sphere and the gap to the next one.
    SetVelocities(solver, column, {0.f, -20.f, 0.f});
    auto closest{1.f};
    for (int frame{0}; frame < 180; ++frame) {
        solver.Step(Step);
        for (auto i{column.First}; i + 1 < column.First + column.Count; ++i) {
            closest = std::min(closest, solver.GetPositions()[i + 1].y - solver.GetPositions()[i].y);
        }
    }
    // Each one above the one before it at every step: 9.6 cm at the least (measured), of the 20 of two that touch. 5.4 m under it, when
    // only the pairs that touch going straight are checked.
    EXPECT_GT(closest, 0.05f);
    for (uint32_t i{0}; i < column.Count; ++i) {
        EXPECT_NEAR(solver.GetPositions()[column.First + i].y, BlockRadius * (1.f + 2.f * static_cast<float>(i)), 0.01f) << i;
    }
}

TEST(ParticleSolver, WhatAnImpactLeavesOverlappingIsNotThrownBack) {
    // A column at rest on the floor, hit from above at 36 m/s: 6 cm in a substep, which the spheres under it cannot make room for.
    // Being taken out of each other afterwards is not a motion: counted as one, it throws them back up.
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto column{AddBlock(solver, {0.f, 0.6f, 0.f}, {1, 6, 1}, 2.f * BlockRadius)};
    Simulate(solver, 1.f);
    ASSERT_LT(FastestSpeed(solver, column), 0.05f);
    const auto hammer{solver.AddParticle({0.f, 3.f, 0.f}, BlockMass, BlockRadius)};
    solver.SetVelocity(hammer, {0.f, -36.f, 0.f});

    auto fastestUp{0.f};
    for (int frame{0}; frame < 120; ++frame) {
        solver.Step(Step);
        fastestUp = std::max({fastestUp, FastestUp(solver, column), solver.GetVelocities()[hammer].y});
    }
    // Measured: 1.4 m/s, and 6 with the whole push counted as a motion.
    EXPECT_LT(fastestUp, 3.f);
    EXPECT_LT(FastestSpeed(solver, column), 0.05f) << "at rest again";
    EXPECT_NEAR(solver.GetPositions()[hammer].y, BlockRadius * 13.f, 0.02f) << "on top of the column";
}

TEST(ParticleSolver, ATallColumnRestsOnItsOwnWeight) {
    // What holds each sphere up is the push out of the little overlap with the one under it: that much must count as a motion, or the
    // column sinks into itself (measured: its top is at 3.894 m of 3.9, and at 3.468 when none of it counts).
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto column{AddBlock(solver, {0.f, 2.f, 0.f}, {1, 20, 1}, 2.f * BlockRadius)};
    Simulate(solver, 5.f);
    EXPECT_NEAR(solver.GetPositions()[column.First + 19].y, BlockRadius * 39.f, 0.02f);
    EXPECT_LT(FastestSpeed(solver, column), 0.1f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Objects whose particles do not collide with each other
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A square sheet across the X axis, as a cloth without its threads: side * side particles of 10 g that do not collide with each other,
// 10 cm apart.
ParticleRange AddSheet(ParticleSolver& solver, const glm::vec3 center, const uint32_t side) {
    std::vector<glm::vec3> positions{};
    for (uint32_t y{0}; y < side; ++y) {
        for (uint32_t z{0}; z < side; ++z) {
            positions.push_back(center + (glm::vec3{0.f, y, z} - glm::vec3{0.f, side - 1, side - 1} * 0.5f) * 0.1f);
        }
    }
    return solver.AddParticles(positions, std::vector<float>(positions.size(), 100.f), {.Radius = 0.02f});
}

}

TEST(ParticleSolver, AnObjectWithNothingNearItIsNotSearched) {
    // The particles of a cloth that is waved in the air have nothing to touch, however many of them are next to each other's path.
    ParticleSolver solver{WithoutGravity()};
    const auto sheet{AddSheet(solver, glm::vec3{0.f}, 10)};
    // 2 m in a step.
    SetVelocities(solver, sheet, {120.f, 0.f, 0.f});
    solver.Step(Step);
    EXPECT_EQ(solver.GetSearchedParticleCount(), 0u);

    // Nor do they with a pile that they do not come near: 216 spheres, 10 m to their side.
    static_cast<void>(AddBlock(solver, {0.f, 0.f, 10.f}, {6, 6, 6}));
    solver.Step(Step);
    EXPECT_EQ(solver.GetSearchedParticleCount(), 216u);
    EXPECT_EQ(solver.GetContactPairCount(), 0u);
}

TEST(ParticleSolver, AStepWalksNoFurtherThanTheLastParticle) {
    ParticleSolver solver{};
    const std::vector<glm::vec3> positions(1000, glm::vec3{0.f});
    const std::vector<float> inverseMasses(1000, 1.f);
    const auto many{solver.AddParticles(positions, inverseMasses)};
    const auto few{solver.AddParticles(std::span{positions}.first(5), std::span{inverseMasses}.first(5))};
    // The places at least double when they grow: the free ones after the last particle are not walked.
    EXPECT_GT(solver.GetParticleCount(), 1005u);
    EXPECT_EQ(solver.GetUsedParticleEnd(), 1005u);
    // The free ones before a particle still are: the particles are not moved to fill them.
    solver.RemoveParticles(many);
    EXPECT_EQ(solver.GetUsedParticleEnd(), 1005u);
    solver.RemoveParticles(few);
    EXPECT_EQ(solver.GetUsedParticleEnd(), 0u);
}

TEST(ParticleSolver, OnlyTheParticlesOfAnObjectThatPassNearAnotherAreSearched) {
    ParticleSolver solver{WithoutGravity()};
    // A sheet of 1 m, from -0.45 to 0.45, goes from x = 0 to x = 2 in a step: its corner goes through a sphere on the way.
    static_cast<void>(solver.AddParticle({1.f, -0.45f, -0.45f}, 1.f, 0.1f));
    const auto sheet{AddSheet(solver, glm::vec3{0.f}, 10)};
    SetVelocities(solver, sheet, {120.f, 0.f, 0.f});
    solver.Step(Step);
    // The sphere, and the 2 * 2 particles of the corner: the next ones pass 20 cm from its center, and they are 2 cm thick.
    EXPECT_EQ(solver.GetSearchedParticleCount(), 5u);
    // The one in the corner, and the two next to it, which pass 10 cm from the center: not the fourth, 14 cm from it.
    EXPECT_EQ(solver.GetContactPairCount(), 3u);
}

TEST(ParticleSolver, AFastParticleDoesNotMissAnObjectAtRest) {
    ParticleSolver solver{WithoutGravity()};
    static_cast<void>(AddSheet(solver, glm::vec3{0.f}, 10));
    // From x = -1 to 1, through the sheet at one of its particles.
    const auto bullet{solver.AddParticle({-1.f, 0.05f, 0.05f}, 1.f, 0.1f)};
    solver.SetVelocity(bullet, {120.f, 0.f, 0.f});
    solver.Step(Step);
    // That particle, and the four around it, 10 cm from the path.
    EXPECT_EQ(solver.GetContactPairCount(), 5u);
}

TEST(ParticleSolver, TwoObjectsCollideWithEachOtherAndNotWithThemselves) {
    ParticleSolver solver{WithoutGravity()};
    // Two sheets, each particle of one 3 cm from the same particle of the other: closer than they are thick.
    const auto first{AddSheet(solver, glm::vec3{0.f}, 5)};
    const auto second{AddSheet(solver, {0.03f, 0.f, 0.f}, 5)};
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), 25u);
    EXPECT_NEAR(solver.GetDistance(first.First, second.First), 0.04f, 1e-5f) << "pushed apart";
    EXPECT_NEAR(solver.GetDistance(first.First, first.First + 1), 0.1f, 1e-5f) << "and not the ones of a sheet";

    // And one that goes through the two, from x = -1 to 1.
    const auto fast{AddSheet(solver, {-1.f, 0.f, 0.f}, 5)};
    SetVelocities(solver, fast, {120.f, 0.f, 0.f});
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), 75u) << "each particle and the same one of the other two sheets";
}

TEST(ParticleSolver, AColumnOfObjectsAndParticlesThatLandsFastDoesNotGoThroughItself) {
    // As a column of spheres that collide with everything: what the floor stops, stops what is behind it, whatever the two are.
    for (const auto everyOtherIsLoose : {true, false}) {
        SCOPED_TRACE(everyOtherIsLoose ? "objects and loose particles" : "objects");
        ParticleSolver solver{};
        solver.SetPlanes(std::vector{Floor});
        std::vector<uint32_t> column{};
        for (int i{0}; i < 8; ++i) {
            const glm::vec3 position{0.f, 2.23f + 0.22f * static_cast<float>(i), 0.f};
            constexpr float inverseMass{1.f / BlockMass};
            // An object of a single particle.
            const ParticleCollision collision{.Radius = BlockRadius, .WithEachOther = everyOtherIsLoose && i % 2 == 0};
            column.push_back(solver.AddParticles({&position, 1}, {&inverseMass, 1}, collision).First);
            // 33 cm in a step: more than a sphere and the gap to the next one.
            solver.SetVelocity(column.back(), {0.f, -20.f, 0.f});
        }
        auto closest{1.f};
        for (int frame{0}; frame < 180; ++frame) {
            solver.Step(Step);
            for (auto i{0uz}; i + 1 < column.size(); ++i) {
                closest = std::min(closest, solver.GetPositions()[column[i + 1]].y - solver.GetPositions()[column[i]].y);
            }
        }
        EXPECT_GT(closest, 0.05f);
        for (auto i{0uz}; i < column.size(); ++i) {
            EXPECT_NEAR(solver.GetPositions()[column[i]].y, BlockRadius * (1.f + 2.f * static_cast<float>(i)), 0.01f) << i;
        }
    }
}

TEST(ParticleSolver, WhatTheFloorStopsStopsWhatIsBehindItWhateverTheTwoAre) {
    // Two spheres fall together, 33 cm in a step, and only the lower one reaches the floor in the step in which it lands: 2 cm apart
    // and as fast, the two were not going to touch.
    for (const auto lowerIsLoose : {true, false}) {
        for (const auto upperIsLoose : {true, false}) {
            SCOPED_TRACE(testing::Message() << "the lower one is " << (lowerIsLoose ? "loose" : "an object") << ", the upper one " << (upperIsLoose ? "loose" : "an object"));
            ParticleSolver solver{WithoutGravity()};
            solver.SetPlanes(std::vector{Floor});
            constexpr float inverseMass{1.f / BlockMass};
            const auto add{[&](const glm::vec3 position, const bool isLoose) {
                const auto particle{solver.AddParticles({&position, 1}, {&inverseMass, 1}, {.Radius = BlockRadius, .WithEachOther = isLoose}).First};
                solver.SetVelocity(particle, {0.f, -20.f, 0.f});
                return particle;
            }};
            // The lower one is at 0.35 m when its third step begins.
            const auto lower{add({0.f, 0.35f + 2.f * 20.f * Step, 0.f}, lowerIsLoose)};
            const auto upper{add({0.f, 0.57f + 2.f * 20.f * Step, 0.f}, upperIsLoose)};
            auto closest{1.f};
            for (int frame{0}; frame < 6; ++frame) {
                solver.Step(Step);
                closest = std::min(closest, solver.GetPositions()[upper].y - solver.GetPositions()[lower].y);
            }
            // Measured: 18.8 cm at the least, of the 20 of two that touch, and 13.7 when the upper one is not found in that step.
            EXPECT_GT(closest, 0.17f);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Planes that move
// ---------------------------------------------------------------------------------------------------------------------

TEST(ParticleSolver, APlaneThatRisesCarriesWhatRestsOnItAndThrowsItWhenItStops) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.5f);

    // 3 m/s: 5 cm in each step.
    auto height{0.f};
    for (int frame{0}; frame < 30; ++frame) {
        height += 0.05f;
        solver.MovePlane(0, {.Normal = {0.f, 1.f, 0.f}, .Distance = -height});
        solver.Step(Step);
        ASSERT_NEAR(solver.GetPositions()[ball].y, height + 0.1f, 2e-3f) << "frame " << frame;
    }
    EXPECT_NEAR(solver.GetVelocities()[ball].y, 3.f, 0.05f);
    EXPECT_NEAR(solver.GetPlanes()[0].Distance, -height, 1e-6f);

    // The plane stops, the ball goes on: as high as its speed takes it, v^2 / 2g.
    auto highest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        solver.Step(Step);
        highest = std::max(highest, solver.GetPositions()[ball].y - height - 0.1f);
    }
    EXPECT_NEAR(highest, 3.f * 3.f / (2.f * Gravity), 0.02f);
}

TEST(ParticleSolver, APlaneThatRisesThrowsAPileAtItsSpeed) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto pile{AddBlock(solver, {0.f, 0.7f, 0.f}, {3, 6, 3})};
    Simulate(solver, 2.f);
    // 30 m/s: half a meter in each step, for a tenth of a second.
    auto height{0.f};
    for (int frame{0}; frame < 6; ++frame) {
        height += 0.5f;
        solver.MovePlane(0, {.Normal = {0.f, 1.f, 0.f}, .Distance = -height});
        solver.Step(Step);
    }
    // Measured: 31.4 m/s, and 48.5 with every push out of an overlap counted as a motion.
    EXPECT_GT(FastestUp(solver, pile), 27.f);
    EXPECT_LT(FastestUp(solver, pile), 33.f);

    // They fly for 6 seconds, and once they are back they stay down.
    Simulate(solver, 8.f);
    auto fastestUp{0.f};
    for (int frame{0}; frame < 240; ++frame) {
        solver.Step(Step);
        fastestUp = std::max(fastestUp, FastestUp(solver, pile));
    }
    // Measured: 0.0002 m/s. It was 33 m/s: the ones that landed threw the ones that lay there, again and again.
    EXPECT_LT(fastestUp, 1.f);
}

TEST(ParticleSolver, APlanePutAtOnceTakesOutWhatIsUnderItWithoutThrowingIt) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto pile{AddBlock(solver, {0.f, 0.7f, 0.f}, {3, 6, 3})};
    Simulate(solver, 2.f);
    // 2 m higher, above the whole pile.
    solver.SetPlanes(std::vector{Plane{.Normal = {0.f, 1.f, 0.f}, .Distance = -2.f}});
    auto fastestUp{0.f};
    for (int frame{0}; frame < 240; ++frame) {
        solver.Step(Step);
        fastestUp = std::max(fastestUp, FastestUp(solver, pile));
    }
    for (auto i{pile.First}; i < pile.First + pile.Count; ++i) {
        ASSERT_GE(solver.GetPositions()[i].y, 2.f + BlockRadius - 1e-3f);
    }
    // Measured: 2.8 m/s, while the 54 spheres that the plane left in a single layer make room for each other. 50 m/s with every push
    // counted as a motion.
    EXPECT_LT(fastestUp, 5.f);
    EXPECT_GT(ClosestTwo(solver, pile), 0.19f) << "out of each other again";
}

TEST(ParticleSolver, TwoSpheresInTheSamePlaceAreTakenApart) {
    // Where a plane that is put over a pile leaves the spheres of each of its columns.
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto first{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    const auto second{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    auto fastest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        solver.Step(Step);
        fastest = std::max({fastest, glm::length(solver.GetVelocities()[first]), glm::length(solver.GetVelocities()[second])});
    }
    EXPECT_GE(solver.GetDistance(first, second), 0.2f - 1e-3f);
    EXPECT_LT(fastest, 1.f) << "and not thrown";
}

TEST(ParticleSolver, APlaneThatTurnsLiftsWhatIsFurtherFromTheHingeFaster) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto near{solver.AddParticle({1.f, 0.1f, 0.f}, 1.f, 0.1f)};
    const auto far{solver.AddParticle({3.f, 0.1f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.5f);
    // Around the Z axis, 0.3 radians each second: the side of +X goes up.
    constexpr float turnSpeed{0.3f};
    auto plane{Floor};
    for (int frame{1}; frame <= 20; ++frame) {
        const auto angle{turnSpeed * Step * static_cast<float>(frame)};
        plane = {.Normal = {-std::sin(angle), std::cos(angle), 0.f}, .Distance = 0.f};
        solver.MovePlane(0, plane);
        solver.Step(Step);
    }
    for (const auto ball : {near, far}) {
        const auto position{solver.GetPositions()[ball]};
            EXPECT_NEAR(glm::dot(plane.Normal, position), 0.1f, 2e-3f) << "on the plane";
        // As fast as the plane goes where the ball is.
        EXPECT_NEAR(glm::dot(plane.Normal, solver.GetVelocities()[ball]), turnSpeed * position.x, 0.05f);
    }
}

TEST(ParticleSolver, APlaneTurnedOverIsPutAtOnce) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    // A ceiling at 5 m: no plane is halfway from a floor to it.
    constexpr Plane ceiling{.Normal = {0.f, -1.f, 0.f}, .Distance = 5.f};
    solver.MovePlane(0, ceiling);
    EXPECT_EQ(solver.GetPlanes()[0].Normal, ceiling.Normal);
    EXPECT_EQ(solver.GetPlanes()[0].Distance, ceiling.Distance);
}

TEST(ParticleSolver, TranslatingMovesThePlanesWithTheParticles) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.5f);
    solver.Translate({1.f, 50.f, 0.f});
    Simulate(solver, 0.5f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[ball], glm::vec3(1.f, 50.1f, 0.f), 1e-3f);
    EXPECT_NEAR(glm::length(solver.GetVelocities()[ball]), 0.f, 1e-3f);
}

// ---------------------------------------------------------------------------------------------------------------------
// The colors of the constraints
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// What the colors are for: no two constraints of a color move the same particle.
void ExpectThatNoColorMovesAParticleTwice(const ParticleSolver& solver) {
    const auto constraints{solver.GetDistanceConstraints()};
    const auto colors{solver.GetConstraintColors()};
    ASSERT_EQ(constraints.size(), colors.size());
    // For each particle, the colors of the constraints that move it.
    std::vector<uint64_t> taken(solver.GetPositions().size(), 0);
    for (auto i{0uz}; i < constraints.size(); ++i) {
        // The serial ones may, and the others have none.
        if (colors[i] >= VE::Constraint::SerialColor) {
            continue;
        }
        for (const auto particle : {constraints[i].First, constraints[i].Second}) {
            if (solver.GetInverseMasses()[particle] > 0.f) {
                ASSERT_EQ(taken[particle] & (uint64_t{1} << colors[i]), 0u) << "constraint " << i << ", particle " << particle;
                taken[particle] |= uint64_t{1} << colors[i];
            }
        }
    }
}

// A rope of 1 kg that hangs from a fixed particle at position, towards -Y: 10 cm between a particle and the next.
std::vector<uint32_t> AddChain(ParticleSolver& solver, const glm::vec3 position, const uint32_t segments) {
    std::vector particles{solver.AddFixedParticle(position)};
    for (uint32_t i{1}; i <= segments; ++i) {
        particles.push_back(solver.AddParticle(position - glm::vec3{0.f, 0.1f * static_cast<float>(i), 0.f}, 1.f / static_cast<float>(segments)));
        solver.AddDistanceConstraint(particles[i - 1], particles[i]);
    }
    return particles;
}

// A square grid of particles linked as the ones of a cloth: along its sides, along the two diagonals of each square, and each with
// the second next one along the sides. Its first row is fixed.
ParticleRange AddClothGrid(ParticleSolver& solver, const uint32_t side) {
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    for (uint32_t row{0}; row < side; ++row) {
        for (uint32_t column{0}; column < side; ++column) {
            positions.emplace_back(0.1f * static_cast<float>(column), 0.f, 0.1f * static_cast<float>(row));
            inverseMasses.push_back(row == 0 ? 0.f : 100.f);
        }
    }
    const auto particles{solver.AddParticles(positions, inverseMasses)};
    std::vector<DistanceConstraint> constraints{};
    const auto link{[&](const uint32_t row, const uint32_t column, const uint32_t otherRow, const uint32_t otherColumn) {
        if (otherRow < side && otherColumn < side) {
            const auto first{particles.First + row * side + column};
            const auto second{particles.First + otherRow * side + otherColumn};
            constraints.push_back({.First = first, .Second = second, .RestLength = glm::distance(positions[first - particles.First], positions[second - particles.First])});
        }
    }};
    for (uint32_t row{0}; row < side; ++row) {
        for (uint32_t column{0}; column < side; ++column) {
            link(row, column, row, column + 1);
            link(row, column, row + 1, column);
            link(row, column, row + 1, column + 1);
            link(row, column + 1, row + 1, column);
            link(row, column, row, column + 2);
            link(row, column, row + 2, column);
        }
    }
    static_cast<void>(solver.AddDistanceConstraints(constraints));
    return particles;
}

}

TEST(ParticleSolver, TheConstraintsOfARopeHaveTwoColors) {
    ParticleSolver solver{};
    static_cast<void>(AddChain(solver, glm::vec3{0.f}, 20));
    // Every other one.
    EXPECT_EQ(solver.GetConstraintColorCount(), 2u);
    ExpectThatNoColorMovesAParticleTwice(solver);
}

TEST(ParticleSolver, TheConstraintsOfAClothHaveFewColors) {
    ParticleSolver solver{};
    static_cast<void>(AddClothGrid(solver, 21));
    ExpectThatNoColorMovesAParticleTwice(solver);
    // 12 constraints move a particle in the middle of the cloth: there cannot be fewer colors than that.
    EXPECT_GE(solver.GetConstraintColorCount(), 12u);
    // Measured: 13, taking for each constraint the first color that is free.
    EXPECT_LE(solver.GetConstraintColorCount(), 16u);
}

TEST(ParticleSolver, ConstraintsOfTheSameColorHoldOntoAFixedParticle) {
    // They do not move it: a thousand ropes that hang from the same point are not a thousand colors.
    ParticleSolver solver{};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    for (int i{1}; i <= 100; ++i) {
        solver.AddDistanceConstraint(anchor, solver.AddParticle({static_cast<float>(i), 0.f, 0.f}, 1.f));
    }
    EXPECT_EQ(solver.GetConstraintColorCount(), 1u);
    // And the ones that move nothing have none.
    const auto rod{solver.AddDistanceConstraint(anchor, solver.AddFixedParticle({0.f, 1.f, 0.f}))};
    EXPECT_EQ(solver.GetConstraintColors()[rod], VE::Constraint::NoColor);
}

TEST(ParticleSolver, TheConstraintsBeyondTheColorsAreSolvedOneAfterTheOther) {
    // A hub that 100 rods move, each to a weight a meter from it: 63 colors, and the serial one for the other 37.
    ParticleSolver solver{WithoutGravity()};
    const auto hub{solver.AddParticle(glm::vec3{0.f}, 1.f)};
    std::vector<uint32_t> weights{};
    for (int i{0}; i < 100; ++i) {
        const auto angle{2.f * glm::pi<float>() * static_cast<float>(i) / 100.f};
        weights.push_back(solver.AddParticle({std::cos(angle), std::sin(angle), 0.f}, 0.01f));
        solver.AddDistanceConstraint(hub, weights.back());
    }
    EXPECT_EQ(solver.GetConstraintColorCount(), VE::Constraint::SerialColor + 1u);
    EXPECT_EQ(std::ranges::count(solver.GetConstraintColors(), VE::Constraint::SerialColor), 37);
    ExpectThatNoColorMovesAParticleTwice(solver);

    // All of them hold: the hub (1 kg, at 1 m/s) takes the weights (1 kg in all) with it, and they share its momentum.
    solver.SetVelocity(hub, {0.f, 0.f, 1.f});
    Simulate(solver, 1.f);
    auto momentum{solver.GetVelocities()[hub].z};
    for (const auto weight : weights) {
        ASSERT_NEAR(solver.GetDistance(hub, weight), 1.f, 1e-3f);
        ASSERT_GT(solver.GetPositions()[weight].z, 0.05f);
        momentum += 0.01f * solver.GetVelocities()[weight].z;
    }
    EXPECT_NEAR(momentum, 1.f, 1e-3f);
}

TEST(ParticleSolver, TheColorsOfRemovedConstraintsAreFreeAgain) {
    ParticleSolver solver{};
    const auto chain{AddChain(solver, glm::vec3{0.f}, 10)};
    // The same constraints, removed and added again a hundred times: with their colors still taken, they would get new ones each time.
    std::vector<DistanceConstraint> constraints{};
    for (auto i{2uz}; i < chain.size(); ++i) {
        constraints.push_back({.First = chain[i - 2], .Second = chain[i], .RestLength = 0.2f});
    }
    for (int i{0}; i < 100; ++i) {
        const auto range{solver.AddDistanceConstraints(constraints)};
        ASSERT_EQ(solver.GetConstraintColorCount(), 4u);
        ExpectThatNoColorMovesAParticleTwice(solver);
        solver.RemoveDistanceConstraints(range);
    }
    EXPECT_EQ(solver.GetConstraintColorCount(), 2u);
}

TEST(ParticleSolver, ConstraintsAddedAndRemovedBetweenTwoStepsAreTheOnesThatAreSolved) {
    ParticleSolver solver{};
    const auto anchor{solver.AddFixedParticle(glm::vec3{0.f})};
    const auto weight{solver.AddParticle({0.f, -1.f, 0.f}, 1.f)};
    Simulate(solver, 0.1f);
    EXPECT_LT(solver.GetPositions()[weight].y, -1.01f) << "it falls";

    const auto rod{solver.AddDistanceConstraint(anchor, weight)};
    const auto length{solver.GetDistance(anchor, weight)};
    Simulate(solver, 0.5f);
    EXPECT_NEAR(solver.GetDistance(anchor, weight), length, 1e-4f) << "it hangs";

    solver.RemoveDistanceConstraints({rod, 1});
    Simulate(solver, 0.5f);
    EXPECT_GT(solver.GetDistance(anchor, weight), length + 0.5f) << "it falls again";
}

// ---------------------------------------------------------------------------------------------------------------------
// Objects that are kept out of themselves
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// Two layers of side * side particles, 10 cm apart in each, the upper one over the lower one: a single object, as a cloth
// folded in two without its threads. The particles of the lower layer are fixed; the upper one is the second half of the range.
template<typename Solver>
ParticleRange AddTwoLayers(Solver& solver, const float lowerHeight, const float upperHeight, const uint32_t side, const ParticleCollision collision) {
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    for (const auto height : {lowerHeight, upperHeight}) {
        for (uint32_t x{0}; x < side; ++x) {
            for (uint32_t z{0}; z < side; ++z) {
                positions.emplace_back(0.1f * static_cast<float>(x), height, 0.1f * static_cast<float>(z));
                inverseMasses.push_back(height == lowerHeight ? 0.f : 100.f);
            }
        }
    }
    return solver.AddParticles(positions, inverseMasses, collision);
}

}

TEST(ParticleSolver, TheParticlesOfAnObjectAreKeptApartByItsSelfDistance) {
    ParticleSolver solver{WithoutGravity()};
    // 30 cm apart when the object is at rest, and coming together.
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.3f, 0.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.2f})};
    solver.SetVelocity(object.First, {1.f, 0.f, 0.f});
    solver.SetVelocity(object.First + 1, {-1.f, 0.f, 0.f});
    for (int frame{0}; frame < 30; ++frame) {
        solver.Step(Step);
        ASSERT_GE(solver.GetDistance(object.First, object.First + 1), 0.2f - 1e-4f) << "frame " << frame;
    }
    EXPECT_NEAR(solver.GetDistance(object.First, object.First + 1), 0.2f, 1e-3f) << "they met, and stopped";
    EXPECT_EQ(solver.GetContactPairCount(), 1u);
}

TEST(ParticleSolver, TwoParticlesThatAreNextToEachOtherAtRestGoThroughEachOther) {
    ParticleSolver solver{WithoutGravity()};
    // 5 cm apart at rest, closer than the object is kept out of itself: what links them holds them, and here nothing does. And
    // a third one, 20 cm from the first, which is kept out.
    const std::vector positions{glm::vec3{3.f, 1.f, 2.f}, glm::vec3{3.05f, 1.f, 2.f}, glm::vec3{3.f, 1.2f, 2.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>{1.f, 1.f, 0.f}, {.SelfDistance = 0.1f})};
    solver.SetVelocity(object.First, {1.f, 1.f, 0.f});
    for (int frame{0}; frame < 30; ++frame) {
        solver.Step(Step);
        ASSERT_GE(solver.GetDistance(object.First, object.First + 2), 0.1f - 1e-4f) << "frame " << frame;
    }
    EXPECT_GT(solver.GetPositions()[object.First].x, 3.4f) << "through the second one";
    EXPECT_EQ(solver.GetPositions()[object.First + 1], positions[1]);
}

TEST(ParticleSolver, ALayerOfAnObjectThatIsKeptOutOfItselfLiesOnAnotherOne) {
    for (const auto selfDistance : {0.1f, 0.f}) {
        SCOPED_TRACE(selfDistance);
        ParticleSolver solver{};
        const auto layers{AddTwoLayers(solver, 0.f, 0.5f, 4, {.SelfDistance = selfDistance})};
        Simulate(solver, 1.f);
        for (uint32_t i{0}; i < 16; ++i) {
            const auto height{solver.GetPositions()[layers.First + 16 + i].y};
            if (selfDistance > 0.f) {
                // Each particle over the same one of the lower layer.
                ASSERT_NEAR(height, 0.1f, 5e-3f) << "particle " << i;
            } else {
                ASSERT_LT(height, -1.f) << "particle " << i << " goes through";
            }
        }
    }
}

TEST(ParticleSolver, AnObjectKeptOutOfItselfThatIsCarriedHasNoMorePairsToCheck) {
    // Only the pairs that are near when the step begins, within what the particles travel in it: in two layers that are 50 cm
    // apart, none of a particle of one and a particle of the other, however fast both are told to go. And of two of a layer, not
    // the ones next to each other, which go through each other.
    ParticleSolver still{WithoutGravity()};
    static_cast<void>(AddTwoLayers(still, 0.f, 0.5f, 4, {.SelfDistance = 0.1f}));
    still.Step(Step);
    const auto pairsWhenStill{still.GetContactPairCount()};
    // In a layer of 4 by 4, 10 cm apart, the pairs within 30 cm that are not next to each other: 54 of the 120, less the 24 next
    // to each other... counted: 37 in each layer, of which the fixed one has none (nothing moves two fixed particles).
    EXPECT_GT(pairsWhenStill, 0u);
    EXPECT_LE(pairsWhenStill, 120u) << "none between the layers, which would be 256 more";

    ParticleSolver solver{WithoutGravity()};
    const auto layers{AddTwoLayers(solver, 0.f, 0.5f, 4, {.SelfDistance = 0.1f})};
    for (auto i{layers.First + 16}; i < layers.First + 32; ++i) {
        solver.SetVelocity(i, {120.f, 0.f, 0.f});
    }
    for (auto i{layers.First}; i < layers.First + 16; ++i) {
        solver.MoveFixedParticle(i, solver.GetPositions()[i] + glm::vec3{2.f, 0.f, 0.f});
    }
    solver.Step(Step);
    EXPECT_EQ(solver.GetContactPairCount(), pairsWhenStill);

    // And each particle with the one over it, at the least, when a layer is carried into the other: 15 cm apart, further than
    // they are kept, until the lower one goes up by 20 in a step.
    ParticleSolver into{WithoutGravity()};
    const auto meeting{AddTwoLayers(into, 0.f, 0.15f, 4, {.SelfDistance = 0.1f})};
    for (auto i{meeting.First}; i < meeting.First + 16; ++i) {
        into.MoveFixedParticle(i, into.GetPositions()[i] + glm::vec3{0.f, 0.2f, 0.f});
    }
    into.Step(Step);
    EXPECT_GE(into.GetContactPairCount(), 16u);
    for (uint32_t i{0}; i < 16; ++i) {
        EXPECT_GT(into.GetPositions()[meeting.First + 16 + i].y, 0.3f - 1e-3f) << "carried by the one under it, particle " << i;
    }
}

TEST(ParticleSolver, AnObjectKeptOutOfItselfTouchesTheOthersAtItsRadius) {
    ParticleSolver solver{};
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.3f, 0.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>(2, 0.f), {.Radius = 0.02f, .SelfDistance = 0.2f})};
    const auto ball{solver.AddParticle({0.f, 0.5f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 1.f);
    EXPECT_NEAR(solver.GetDistance(object.First, ball), 0.12f, 1e-3f);
}

TEST(ParticleSolver, AParticleOfAnObjectKeptOutOfItselfGoesNoFurtherThanAPartOfThatInASubstep) {
    ParticleSolver solver{WithoutGravity()};
    // Far from each other: nothing touches. Kept 10 cm apart: 2 cm in a substep, 20 cm in a step of 10, which is 12 m/s.
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.f, 50.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.1f})};
    const auto free{solver.AddParticle({0.f, -50.f, 0.f}, 1.f)};
    constexpr glm::vec3 fast{60.f, 0.f, 80.f};
    solver.SetVelocity(object.First, fast);
    solver.SetVelocity(object.First + 1, {3.f, 0.f, 4.f});
    solver.SetVelocity(free, fast);
    solver.Step(Step);
    constexpr auto limit{VE::Particle::SelfTravelShare * 0.1f * 10.f};
    EXPECT_VEC3_NEAR(solver.GetPositions()[object.First], glm::normalize(fast) * limit, 1e-5f) << "the same way, slower";
    EXPECT_VEC3_NEAR(solver.GetVelocities()[object.First], glm::normalize(fast) * limit / Step, 1e-3f) << "and it stays slower";
    EXPECT_VEC3_NEAR(solver.GetPositions()[object.First + 1], glm::vec3(0.f, 50.f, 0.f) + glm::vec3(3.f, 0.f, 4.f) * Step, 1e-5f) << "slow enough";
    EXPECT_VEC3_NEAR(solver.GetPositions()[free], glm::vec3(0.f, -50.f, 0.f) + fast * Step, 1e-4f) << "not kept out of anything";
}

TEST(ParticleSolver, TheMoreTheSubstepsTheFasterAParticleOfAnObjectKeptOutOfItselfGoes) {
    ParticleSolver solver{WithoutGravity(20)};
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.f, 50.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.1f})};
    solver.SetVelocity(object.First, {100.f, 0.f, 0.f});
    solver.Step(Step);
    EXPECT_NEAR(solver.GetPositions()[object.First].x, VE::Particle::SelfTravelShare * 0.1f * 20.f, 1e-5f);
}

TEST(ParticleSolver, WhatFallsAndIsKeptOutOfItselfStopsGettingFaster) {
    ParticleSolver solver{};
    const std::vector positions{glm::vec3{0.f}, glm::vec3{50.f, 0.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.1f})};
    // 3 s: 29 m/s, were it free.
    Simulate(solver, 3.f);
    EXPECT_NEAR(solver.GetVelocities()[object.First].y, -VE::Particle::SelfTravelShare * 0.1f * 10.f / Step, 1e-3f);
}

TEST(ParticleSolver, ParticlesThatAreCarriedMoveAsAWholeWithTheirVelocities) {
    ParticleSolver solver{WithoutGravity()};
    const std::vector positions{glm::vec3{1.f, 0.f, 0.f}, glm::vec3{1.f, 1.f, 0.f}, glm::vec3{2.f, 0.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>{0.f, 1.f, 1.f})};
    const auto other{solver.AddParticle({5.f, 5.f, 5.f}, 1.f)};
    solver.SetVelocity(object.First + 1, {1.f, 0.f, 0.f});
    solver.SetVelocity(other, {1.f, 0.f, 0.f});
    // A quarter of a turn around Z, about the first one, and then 3 m along Z.
    const auto turn{glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f})};
    solver.CarryParticles(object, {1.f, 0.f, 0.f}, turn, {0.f, 0.f, 3.f});
    EXPECT_VEC3_NEAR(solver.GetPositions()[object.First], glm::vec3(1.f, 0.f, 3.f), 1e-6f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[object.First + 1], glm::vec3(0.f, 0.f, 3.f), 1e-6f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[object.First + 2], glm::vec3(1.f, 1.f, 3.f), 1e-6f);
    EXPECT_VEC3_NEAR(solver.GetVelocities()[object.First + 1], glm::vec3(0.f, 1.f, 0.f), 1e-6f) << "turned with it";
    EXPECT_EQ(solver.GetPositions()[other], glm::vec3(5.f, 5.f, 5.f));
    EXPECT_EQ(solver.GetVelocities()[other], glm::vec3(1.f, 0.f, 0.f));
    // Not a motion: they go on from there as they were going, and the still one is still.
    solver.Step(Step);
    EXPECT_VEC3_NEAR(solver.GetPositions()[object.First + 1], glm::vec3(0.f, Step, 3.f), 1e-6f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[object.First + 2], glm::vec3(1.f, 1.f, 3.f), 1e-6f);
    EXPECT_VEC3_NEAR(solver.GetVelocities()[object.First + 2], glm::vec3(0.f), 1e-6f);
}

TEST(ParticleSolver, WhatIsKeptOutOfItselfLeavesAFloorItIsUnderAsFastAsItMayGo) {
    ParticleSolver solver{WithoutGravity()};
    // A meter under a floor that is put on them: two of an object that is kept out of itself, far from each other, and one that
    // is not.
    const std::vector positions{glm::vec3{0.f, -1.f, 0.f}, glm::vec3{50.f, -1.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.Radius = 0.02f, .SelfDistance = 0.1f})};
    const auto ball{solver.AddParticle({20.f, -1.f, 0.f}, 1.f, 0.02f)};
    solver.SetPlanes(std::vector{Floor});
    solver.Step(Step);
    // 2 cm in each of the 10 substeps: a fifth of how far they are kept. The other one, all the way.
    EXPECT_NEAR(solver.GetPositions()[object.First].y, -0.8f, 1e-5f);
    EXPECT_NEAR(solver.GetPositions()[object.First + 1].y, -0.8f, 1e-5f);
    EXPECT_NEAR(solver.GetPositions()[ball].y, 0.02f, 1e-6f);
    // Out in another 4 steps and a substep, and still: taken out, not thrown.
    Simulate(solver, 6.f * Step);
    EXPECT_NEAR(solver.GetPositions()[object.First].y, 0.02f, 1e-5f);
    EXPECT_LT(glm::length(solver.GetVelocities()[object.First]), 1e-3f);
}

TEST(ParticleSolver, WhatTakesThePlaceOfAnObjectKeptOutOfItselfIsNot) {
    ParticleSolver solver{WithoutGravity()};
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.3f, 0.f, 0.f}};
    const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.2f})};
    solver.RemoveParticles(object);
    const auto other{solver.AddParticles(positions, std::vector<float>(2, 1.f))};
    ASSERT_EQ(other.First, object.First);
    // Still, and then moving: nothing is looked for around them.
    solver.Step(Step);
    solver.SetVelocity(other.First, {1.f, 0.f, 0.f});
    Simulate(solver, 0.5f);
    EXPECT_GT(solver.GetPositions()[other.First].x, solver.GetPositions()[other.First + 1].x) << "through the other one";
    EXPECT_EQ(solver.GetContactPairCount(), 0u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Friction
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A plane through the origin that goes down towards +X, by this many degrees.
Plane Slope(const float degrees) {
    return {.Normal = {std::sin(glm::radians(degrees)), std::cos(glm::radians(degrees)), 0.f}, .Distance = 0.f};
}

// A block of spheres of 10 cm that collide with everything, a little out of order so that they do not stay in columns: the
// lowest ones a little over the floor.
template<typename Solver>
ParticleRange AddUnevenBlock(Solver& solver, const glm::uvec3 counts) {
    std::mt19937 random{7};
    std::uniform_real_distribution<float> jitter{-0.02f, 0.02f};
    std::vector<glm::vec3> positions{};
    for (uint32_t x{0}; x < counts.x; ++x) {
        for (uint32_t y{0}; y < counts.y; ++y) {
            for (uint32_t z{0}; z < counts.z; ++z) {
                positions.emplace_back(static_cast<float>(x) * 0.22f + jitter(random), 0.15f + static_cast<float>(y) * 0.22f, static_cast<float>(z) * 0.22f + jitter(random));
            }
        }
    }
    return solver.AddParticles(positions, std::vector<float>(positions.size(), 20.f), {.Radius = 0.1f, .WithEachOther = true});
}

}

TEST(ParticleSolver, WhatSlidesOnAFloorStopsWhereTheFrictionSays) {
    ParticleSolver solver{{.Friction = 0.5f}};
    solver.SetPlanes(std::vector{Floor});
    const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    solver.SetVelocity(ball, {3.f, 0.f, 0.f});
    Simulate(solver, 2.f);
    // Slowed by the friction times the gravity: it goes v * v / (2 * friction * gravity) far.
    EXPECT_NEAR(solver.GetPositions()[ball].x, 9.f / (2.f * 0.5f * Gravity), 0.02f);
    EXPECT_NEAR(glm::length(solver.GetVelocities()[ball]), 0.f, 1e-3f);
    EXPECT_NEAR(solver.GetPositions()[ball].y, 0.1f, 1e-4f);
}

TEST(ParticleSolver, WithoutFrictionWhatSlidesOnAFloorGoesOn) {
    ParticleSolver solver{};
    solver.SetPlanes(std::vector{Floor});
    const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    solver.SetVelocity(ball, {3.f, 0.f, 0.f});
    Simulate(solver, 2.f);
    EXPECT_NEAR(solver.GetPositions()[ball].x, 6.f, 1e-3f);
}

TEST(ParticleSolver, WhatLiesOnASlopeStaysWhenTheFrictionIsMoreThanItsTangent) {
    // 20 degrees: a tangent of 0.36.
    const auto slope{Slope(20.f)};
    const auto start{slope.Normal * 0.1f};
    {
        ParticleSolver solver{{.Friction = 0.5f}};
        solver.SetPlanes(std::vector{slope});
        const auto ball{solver.AddParticle(start, 1.f, 0.1f)};
        Simulate(solver, 3.f);
        // Taken back in the positions: with the speed taken away afterwards it would go down by 1.6 cm a second.
        EXPECT_LT(glm::distance(solver.GetPositions()[ball], start), 1e-4f);
    }
    {
        // Less: it slides, as fast as what is left of the gravity along the slope makes it.
        ParticleSolver solver{{.Friction = 0.2f}};
        solver.SetPlanes(std::vector{slope});
        const auto ball{solver.AddParticle(start, 1.f, 0.1f)};
        Simulate(solver, 1.f);
        const auto expected{0.5f * Gravity * (std::sin(glm::radians(20.f)) - 0.2f * std::cos(glm::radians(20.f)))};
        EXPECT_NEAR(glm::distance(solver.GetPositions()[ball], start), expected, 0.03f * expected);
        EXPECT_NEAR(glm::dot(solver.GetPositions()[ball], slope.Normal), 0.1f, 1e-4f) << "on the slope";
    }
}

TEST(ParticleSolver, ASphereStaysOnAnotherOneWhenTheFrictionHoldsIt) {
    // On a fixed sphere of half a meter, 10 degrees from its top: a tangent of 0.18.
    const glm::vec3 start{0.6f * std::sin(glm::radians(10.f)), 0.6f * std::cos(glm::radians(10.f)), 0.f};
    for (const auto friction : {0.5f, 0.f}) {
        SCOPED_TRACE(friction);
        ParticleSolver solver{{.Friction = friction}};
        static_cast<void>(solver.AddFixedParticle(glm::vec3{0.f}, 0.5f));
        const auto ball{solver.AddParticle(start, 1.f, 0.1f)};
        Simulate(solver, 3.f);
        if (friction > 0.f) {
            EXPECT_LT(glm::distance(solver.GetPositions()[ball], start), 1e-3f);
        } else {
            EXPECT_LT(solver.GetPositions()[ball].y, -1.f) << "it slid off";
        }
    }
}

TEST(ParticleSolver, FrictionBetweenParticlesSlowsWhatSlidesAndKeepsTheMomentum) {
    // Two spheres that meet off their centers: each goes on along the other, less fast when they hold each other.
    auto speedAlong{0.f};
    for (const auto friction : {0.f, 0.8f}) {
        SCOPED_TRACE(friction);
        ParticleSolver solver{{.Gravity = glm::vec3{0.f}, .Friction = friction}};
        const auto left{solver.AddParticle({-1.f, 0.f, 0.f}, 1.f, 0.2f)};
        const auto right{solver.AddParticle({1.f, 0.3f, 0.f}, 2.f, 0.2f)};
        solver.SetVelocity(left, {3.f, 0.f, 0.f});
        solver.SetVelocity(right, {-1.f, 0.f, 0.f});
        Simulate(solver, 1.f);
        ASSERT_GT(solver.GetPositions()[left].x, solver.GetPositions()[right].x) << "they met, and went past";
        EXPECT_VEC3_NEAR(solver.GetVelocities()[left] * 1.f + solver.GetVelocities()[right] * 2.f, glm::vec3(1.f, 0.f, 0.f), 1e-4f);
        const auto apart{solver.GetVelocities()[left].x - solver.GetVelocities()[right].x};
        if (friction == 0.f) {
            speedAlong = apart;
        } else {
            EXPECT_LT(apart, speedAlong - 0.2f);
            EXPECT_GT(apart, 0.f) << "slowed, not turned back";
        }
    }
}

TEST(ParticleSolver, SpheresMakeAHeapWithFrictionAndALayerWithout) {
    for (const auto friction : {0.5f, 0.f}) {
        SCOPED_TRACE(friction);
        ParticleSolver solver{{.Friction = friction}};
        solver.SetPlanes(std::vector{Floor});
        const auto block{AddUnevenBlock(solver, {4, 6, 4})};
        // What holds never pushes: the energy is never more than it was when they were let go.
        const auto energy{[&] {
            auto total{0.f};
            for (auto i{block.First}; i < block.First + block.Count; ++i) {
                total += 0.5f * glm::dot(solver.GetVelocities()[i], solver.GetVelocities()[i]) + Gravity * solver.GetPositions()[i].y;
            }
            return total;
        }};
        const auto start{energy()};
        for (int frame{0}; frame < 360; ++frame) {
            solver.Step(Step);
            ASSERT_LE(energy(), start * 1.001f) << "frame " << frame;
        }
        auto highest{0.f};
        for (auto i{block.First}; i < block.First + block.Count; ++i) {
            highest = std::max(highest, solver.GetPositions()[i].y);
        }
        // Measured: 1.01 m with friction, of the 1.25 they are let go from, and all on the floor without.
        if (friction > 0.f) {
            EXPECT_GT(highest, 0.35f) << "some lie on the others";
        } else {
            EXPECT_LT(highest, 0.25f) << "they went apart";
        }
    }
}

TEST(ParticleSolver, FrictionTakesNothingFromWhatAContactDoesAlongItsNormal) {
    // A ball that falls on a floor going sideways bounces as high with friction as without.
    auto highestWithout{0.f};
    for (const auto friction : {0.f, 0.5f}) {
        SCOPED_TRACE(friction);
        ParticleSolver solver{{.Restitution = 0.8f, .Friction = friction}};
        solver.SetPlanes(std::vector{Floor});
        const auto ball{solver.AddParticle({0.f, 1.1f, 0.f}, 1.f, 0.1f)};
        solver.SetVelocity(ball, {2.f, 0.f, 0.f});
        auto hasBounced{false};
        auto highest{0.f};
        for (int frame{0}; frame < 90; ++frame) {
            solver.Step(Step);
            hasBounced = hasBounced || solver.GetVelocities()[ball].y > 0.f;
            highest = hasBounced ? std::max(highest, solver.GetPositions()[ball].y) : highest;
        }
        if (friction == 0.f) {
            highestWithout = highest;
        } else {
            EXPECT_NEAR(highest, highestWithout, 1e-3f);
            EXPECT_LT(solver.GetVelocities()[ball].x, 1.9f) << "and it was slowed";
        }
    }

    // Two spheres that meet head on bounce off each other the same, whatever the friction.
    glm::vec3 withoutFriction{};
    for (const auto friction : {0.f, 0.8f}) {
        ParticleSolver solver{{.Gravity = glm::vec3{0.f}, .Restitution = 1.f, .Friction = friction}};
        const auto left{solver.AddParticle({-1.f, 0.f, 0.f}, 1.f, 0.2f)};
        const auto right{solver.AddParticle({1.f, 0.f, 0.f}, 2.f, 0.2f)};
        solver.SetVelocity(left, {3.f, 0.f, 0.f});
        solver.SetVelocity(right, {-1.f, 0.f, 0.f});
        Simulate(solver, 1.f);
        if (friction == 0.f) {
            withoutFriction = solver.GetVelocities()[left];
            EXPECT_LT(withoutFriction.x, -2.f) << "it bounced back";
        } else {
            EXPECT_VEC3_NEAR(solver.GetVelocities()[left], withoutFriction, 1e-4f);
        }
    }
}

TEST(ParticleSolver, TwoSpheresThatOverlapAndGoApartAreNotHeldByTheFriction) {
    // Taken out of each other, which pushes hard: what they do along the push is not sliding.
    ParticleSolver solver{{.Gravity = glm::vec3{0.f}, .Friction = 0.8f}};
    const auto left{solver.AddParticle({0.f, 0.f, 0.f}, 1.f, 0.2f)};
    const auto right{solver.AddParticle({0.3f, 0.f, 0.f}, 1.f, 0.2f)};
    solver.SetVelocity(left, {-0.25f, 0.f, 0.f});
    solver.SetVelocity(right, {0.25f, 0.f, 0.f});
    solver.Step(Step);
    EXPECT_VEC3_NEAR(solver.GetVelocities()[left], glm::vec3(-0.25f, 0.f, 0.f), 1e-4f);
    EXPECT_VEC3_NEAR(solver.GetVelocities()[right], glm::vec3(0.25f, 0.f, 0.f), 1e-4f);
}

// ---------------------------------------------------------------------------------------------------------------------
// The solids
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A sphere of half a meter at the origin.
constexpr Solid Rock{.Shape = SolidSphere{.Radius = 0.5f}, .Position = glm::vec3{0.f}};

// A box 2 m wide and deep and 1 m high, with its top at height 0.
constexpr Solid Table{.Shape = SolidBox{.HalfExtents = {1.f, 0.5f, 1.f}}, .Position = {0.f, -0.5f, 0.f}};

}

// A square of 2 m in the plane of X and Z, around the origin: the two triangles of a mesh.
TriangleBvh MakeSquareMesh() {
    const std::vector vertices{glm::vec3{-1.f, 0.f, -1.f}, glm::vec3{1.f, 0.f, -1.f}, glm::vec3{1.f, 0.f, 1.f}, glm::vec3{-1.f, 0.f, 1.f}};
    const std::vector<uint32_t> indices{0, 2, 1, 0, 3, 2};
    return TriangleBvh{vertices, indices};
}

TEST(ParticleSolver, ASphereRestsOnAMeshAndFallsPastItsEdge) {
    const auto square{MakeSquareMesh()};
    ParticleSolver solver{};
    solver.SetSolids(std::vector{Solid{.Shape = SolidMesh{.Scale = 1.f, .Triangles = &square}, .Position = {0.f, 1.f, 0.f}}});
    const auto onIt{solver.AddParticle({0.3f, 2.f, -0.4f}, 1.f, 0.1f)};
    const auto past{solver.AddParticle({1.5f, 2.f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 3.f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[onIt], glm::vec3(0.3f, 1.1f, -0.4f), 1e-4f);
    EXPECT_LT(glm::length(solver.GetVelocities()[onIt]), 1e-3f) << "at rest, not jittering";
    EXPECT_LT(solver.GetPositions()[past].y, -5.f);
}

TEST(ParticleSolver, AMeshHasTwoSidesAndWhatComesFromOneStaysOnIt) {
    const auto square{MakeSquareMesh()};
    ParticleSolver solver{WithoutGravity()};
    solver.SetSolids(std::vector{Solid{.Shape = SolidMesh{.Scale = 1.f, .Triangles = &square}, .Position = glm::vec3{0.f}}});
    // From above and from below, at 3 m/s: each stops on its side, a radius from the surface.
    const auto above{solver.AddParticle({0.2f, 1.f, 0.f}, 1.f, 0.1f)};
    const auto below{solver.AddParticle({-0.2f, -1.f, 0.f}, 1.f, 0.1f)};
    solver.SetVelocity(above, {0.f, -3.f, 0.f});
    solver.SetVelocity(below, {0.f, 3.f, 0.f});
    Simulate(solver, 1.f);
    EXPECT_NEAR(solver.GetPositions()[above].y, 0.1f, 1e-4f);
    EXPECT_NEAR(solver.GetPositions()[below].y, -0.1f, 1e-4f);
}

TEST(ParticleSolver, WhatGoesThroughATriangleInASubstepIsTakenBack) {
    const auto square{MakeSquareMesh()};
    ParticleSolver solver{WithoutGravity()};
    solver.SetSolids(std::vector{Solid{.Shape = SolidMesh{.Scale = 1.f, .Triangles = &square}, .Position = glm::vec3{0.f}}});
    // 2 cm thick at 60 m/s: 10 cm in a substep, from one side of the square to well beyond the other.
    const auto fast{solver.AddParticle({0.f, 0.5f, 0.f}, 1.f, 0.01f)};
    solver.SetVelocity(fast, {0.f, -60.f, 0.f});
    for (int frame{0}; frame < 30; ++frame) {
        solver.Step(Step);
        ASSERT_GT(solver.GetPositions()[fast].y, 0.f) << "frame " << frame;
    }
    EXPECT_NEAR(solver.GetPositions()[fast].y, 0.01f, 1e-4f);
}

TEST(ParticleSolver, AMeshIsWhereItsSolidIsAsLargeAsItSays) {
    const auto square{MakeSquareMesh()};
    ParticleSolver solver{};
    // Twice as large, 5 m away and tilted by 30 degrees around Z: its surface goes down towards -X... a slope without friction.
    const auto tilt{glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 0.f, 1.f})};
    solver.SetSolids(std::vector{Solid{.Shape = SolidMesh{.Scale = 2.f, .Triangles = &square}, .Position = {5.f, 0.f, 0.f}, .Rotation = tilt}});
    // Over what its size alone adds: 1.5 m from its center along its slope.
    const auto ball{solver.AddParticle(glm::vec3{5.f, 0.f, 0.f} + tilt * glm::vec3{1.5f, 0.5f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.5f);
    // On the plane of the square, a radius from it, and sliding down it.
    const auto fromCenter{glm::conjugate(tilt) * (solver.GetPositions()[ball] - glm::vec3{5.f, 0.f, 0.f})};
    EXPECT_NEAR(fromCenter.y, 0.1f, 1e-3f);
    EXPECT_LT(fromCenter.x, 1.4f) << "down the slope";
    EXPECT_NEAR(fromCenter.z, 0.f, 1e-4f);
}

TEST(ParticleSolver, AMeshThatMovesCarriesAndThrowsWhatLiesOnIt) {
    const auto square{MakeSquareMesh()};
    ParticleSolver solver{{.Friction = 0.5f}};
    Solid lift{.Shape = SolidMesh{.Scale = 1.f, .Triangles = &square}, .Position = glm::vec3{0.f}};
    solver.SetSolids(std::vector{lift});
    const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.5f);
    // Up and sideways at 1 m/s each: the ball goes with it.
    for (int frame{1}; frame <= 60; ++frame) {
        lift.Position = glm::vec3{1.f, 1.f, 0.f} * (Step * static_cast<float>(frame));
        solver.MoveSolid(0, lift);
        solver.Step(Step);
    }
    EXPECT_NEAR(solver.GetPositions()[ball].y, 1.1f, 2e-3f);
    EXPECT_NEAR(solver.GetPositions()[ball].x, 1.f, 0.05f) << "held by the friction";
    EXPECT_NEAR(solver.GetVelocities()[ball].y, 1.f, 0.05f);
}

TEST(ParticleSolver, AMeshSolidWithoutAShapeStopsNothing) {
    ParticleSolver solver{};
    solver.SetSolids(std::vector{Solid{.Shape = SolidMesh{.Scale = 1.f}, .Position = glm::vec3{0.f}}});
    const auto ball{solver.AddParticle({0.f, 1.f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 2.f);
    EXPECT_LT(solver.GetPositions()[ball].y, -5.f);
}

TEST(ParticleSolver, ASphereRestsOnASolid) {
    ParticleSolver solver{};
    auto rock{Rock};
    rock.Position = {5.f, 0.f, 0.f};
    solver.SetSolids(std::vector{Table, rock});
    const auto onTheTable{solver.AddParticle({0.3f, 1.f, -0.4f}, 1.f, 0.1f)};
    // On the top of the rock, where it does not slide off.
    const auto onTheRock{solver.AddParticle({5.f, 1.5f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 3.f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[onTheTable], glm::vec3(0.3f, 0.1f, -0.4f), 1e-4f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[onTheRock], glm::vec3(5.f, 0.6f, 0.f), 1e-4f);
    EXPECT_LT(glm::length(solver.GetVelocities()[onTheTable]), 1e-3f) << "at rest, not jittering";
    EXPECT_LT(glm::length(solver.GetVelocities()[onTheRock]), 1e-3f);
}

TEST(ParticleSolver, ASphereBouncesOnASolidAsOnAPlane) {
    // On a box whose top is where the floor is: the same.
    ParticleSolver onTheBox{{.Restitution = 0.5f, .Friction = 0.3f}};
    onTheBox.SetSolids(std::vector{Table});
    ParticleSolver onTheFloor{{.Restitution = 0.5f, .Friction = 0.3f}};
    onTheFloor.SetPlanes(std::vector{Floor});
    for (auto* const solver : {&onTheBox, &onTheFloor}) {
        solver->SetVelocity(solver->AddParticle({0.f, 1.f, 0.f}, 1.f, 0.1f), {0.5f, 0.f, 0.2f});
    }
    for (int frame{0}; frame < 90; ++frame) {
        onTheBox.Step(Step);
        onTheFloor.Step(Step);
        EXPECT_VEC3_NEAR(onTheBox.GetPositions()[0], onTheFloor.GetPositions()[0], 1e-5f) << "frame " << frame;
    }
    EXPECT_NEAR(onTheBox.GetPositions()[0].y, 0.1f, 0.05f);
}

TEST(ParticleSolver, ASphereSlidesOffASolidSphereUnlessTheFrictionHoldsIt) {
    // 10 degrees from the top of the rock: a tangent of 0.18.
    const glm::vec3 start{0.6f * std::sin(glm::radians(10.f)), 0.6f * std::cos(glm::radians(10.f)), 0.f};
    for (const auto friction : {0.5f, 0.f}) {
        SCOPED_TRACE(friction);
        ParticleSolver solver{{.Friction = friction}};
        solver.SetSolids(std::vector{Rock});
        const auto ball{solver.AddParticle(start, 1.f, 0.1f)};
        for (int frame{0}; frame < 180; ++frame) {
            solver.Step(Step);
            const auto fromTheRock{glm::length(solver.GetPositions()[ball])};
            ASSERT_GE(fromTheRock, 0.6f - 1e-4f) << "frame " << frame << ": in the rock";
        }
        if (friction > 0.f) {
            EXPECT_LT(glm::distance(solver.GetPositions()[ball], start), 1e-3f);
        } else {
            EXPECT_LT(solver.GetPositions()[ball].y, -1.f) << "it slid off";
        }
    }
}

TEST(ParticleSolver, WhatIsInsideASolidIsTakenOutOfTheNearestSideWithoutBeingThrown) {
    ParticleSolver solver{WithoutGravity()};
    solver.SetSolids(std::vector{Table});
    // 5 cm under the top, 10 cm from a side, in the middle.
    const auto nearTheTop{solver.AddParticle({0.2f, -0.05f, 0.3f}, 1.f, 0.1f)};
    const auto nearASide{solver.AddParticle({-0.9f, -0.5f, 0.f}, 1.f, 0.1f)};
    const auto inTheRock{solver.AddParticle({20.f, 0.2f, 0.f}, 1.f, 0.1f)};
    auto rock{Rock};
    rock.Position = {20.f, 0.f, 0.f};
    solver.SetSolids(std::vector{Table, rock});
    auto fastest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        solver.Step(Step);
        for (const auto particle : {nearTheTop, nearASide, inTheRock}) {
            fastest = std::max(fastest, glm::length(solver.GetVelocities()[particle]));
        }
    }
    // Out by its radius, and no further: what was there is not a motion.
    EXPECT_VEC3_NEAR(solver.GetPositions()[nearTheTop], glm::vec3(0.2f, 0.1f, 0.3f), 0.02f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[nearASide], glm::vec3(-1.1f, -0.5f, 0.f), 0.02f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[inTheRock], glm::vec3(20.f, 0.6f, 0.f), 0.02f);
    // As what a plane is put over: 0.26 m/s with these substeps.
    EXPECT_LT(fastest, 0.5f);
}

TEST(ParticleSolver, ASolidThatRisesCarriesWhatRestsOnItAndThrowsItWhenItStops) {
    ParticleSolver solver{};
    solver.SetSolids(std::vector{Table});
    const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.5f);
    // 3 m/s up for half a second.
    auto table{Table};
    for (int frame{0}; frame < 30; ++frame) {
        table.Position.y += 3.f * Step;
        solver.MoveSolid(0, table);
        solver.Step(Step);
        ASSERT_NEAR(solver.GetPositions()[ball].y, table.Position.y + 0.6f, 2e-3f) << "frame " << frame;
    }
    EXPECT_NEAR(solver.GetVelocities()[ball].y, 3.f, 0.05f) << "it has the speed of what carries it";
    // The table stops: the ball goes on, as high as that speed takes it.
    auto highest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        solver.Step(Step);
        highest = std::max(highest, solver.GetPositions()[ball].y - (table.Position.y + 0.6f));
    }
    EXPECT_NEAR(highest, 9.f / (2.f * Gravity), 0.03f);
}

TEST(ParticleSolver, ASolidThatMovesAlongItselfCarriesWhatLiesOnItAsMuchAsTheFrictionHolds) {
    for (const auto friction : {0.5f, 0.f}) {
        SCOPED_TRACE(friction);
        ParticleSolver solver{{.Friction = friction}};
        solver.SetSolids(std::vector{Table});
        const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
        Simulate(solver, 0.2f);
        // 1 m/s sideways for a second.
        auto table{Table};
        for (int frame{0}; frame < 60; ++frame) {
            table.Position.x += Step;
            solver.MoveSolid(0, table);
            solver.Step(Step);
        }
        if (friction > 0.f) {
            // It takes a fifth of a second to get to that speed, pulled by half its weight: 10 cm behind.
            EXPECT_NEAR(solver.GetPositions()[ball].x, 1.f - 1.f / (2.f * 0.5f * Gravity), 0.02f);
            EXPECT_NEAR(solver.GetVelocities()[ball].x, 1.f, 0.01f);
        } else {
            EXPECT_NEAR(solver.GetPositions()[ball].x, 0.f, 1e-4f) << "the table slides under it";
        }
        EXPECT_NEAR(solver.GetPositions()[ball].y, 0.1f, 1e-3f);
    }
}

TEST(ParticleSolver, ASolidThatTurnsCarriesWhatLiesOnItAround) {
    ParticleSolver solver{{.Friction = 0.5f}};
    solver.SetSolids(std::vector{Table});
    const auto ball{solver.AddParticle({0.5f, 0.1f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.2f);
    // A quarter of a turn around the vertical in 1.5 seconds: held by a twentieth of its weight, half a meter from the axis.
    auto table{Table};
    for (int frame{1}; frame <= 90; ++frame) {
        table.Rotation = glm::angleAxis(glm::radians(static_cast<float>(frame)), glm::vec3{0.f, 1.f, 0.f});
        solver.MoveSolid(0, table);
        solver.Step(Step);
    }
    // Where the point of the table it lay on is now, a few centimeters behind and further out.
    EXPECT_VEC3_NEAR(solver.GetPositions()[ball], glm::vec3(0.f, 0.1f, -0.5f), 0.05f);
}

TEST(ParticleSolver, WhatLiesOnABoxThatLeansSlidesDownItsFace) {
    // 30 degrees around Z, without friction: along the face, at half the gravity.
    ParticleSolver solver{};
    auto ramp{Table};
    ramp.Rotation = glm::angleAxis(glm::radians(-30.f), glm::vec3{0.f, 0.f, 1.f});
    solver.SetSolids(std::vector{ramp});
    const auto up{ramp.Rotation * glm::vec3{0.f, 1.f, 0.f}};
    const auto start{ramp.Position + up * 0.6f};
    const auto ball{solver.AddParticle(start, 1.f, 0.1f)};
    Simulate(solver, 0.5f);
    const auto moved{solver.GetPositions()[ball] - start};
    EXPECT_NEAR(glm::dot(moved, up), 0.f, 1e-4f) << "on the face";
    EXPECT_NEAR(glm::length(moved), 0.5f * 0.5f * Gravity * 0.25f, 0.01f);
    EXPECT_GT(moved.x, 0.f) << "down";
}

TEST(ParticleSolver, TranslatingMovesTheSolidsWithTheParticles) {
    ParticleSolver solver{};
    solver.SetSolids(std::vector{Table});
    const auto ball{solver.AddParticle({0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    Simulate(solver, 0.5f);
    solver.Translate({3.f, -40.f, 2.f});
    EXPECT_EQ(solver.GetSolids()[0].Position, glm::vec3(3.f, -40.5f, 2.f));
    Simulate(solver, 0.5f);
    EXPECT_VEC3_NEAR(solver.GetPositions()[ball], glm::vec3(3.f, -39.9f, 2.f), 1e-3f);
    EXPECT_LT(glm::length(solver.GetVelocities()[ball]), 1e-2f);
}

TEST(ParticleSolver, WhatASolidStopsStopsWhatIsBehindIt) {
    // Two spheres fall together, 33 cm in a step, and only the lower one reaches the pillar in the step in which it lands: 2 cm
    // apart and as fast, the two were not going to touch. A pillar of 4 m, with its top at height 0, far from its center.
    ParticleSolver solver{WithoutGravity()};
    solver.SetSolids(std::vector{Solid{.Shape = SolidBox{.HalfExtents = {0.5f, 2.f, 0.5f}}, .Position = {0.f, -2.f, 0.f}}});
    const auto lower{solver.AddParticle({0.f, 0.35f + 2.f * 20.f * Step, 0.f}, 0.05f, 0.1f)};
    const auto upper{solver.AddParticle({0.f, 0.57f + 2.f * 20.f * Step, 0.f}, 0.05f, 0.1f)};
    solver.SetVelocity(lower, {0.f, -20.f, 0.f});
    solver.SetVelocity(upper, {0.f, -20.f, 0.f});
    auto closest{1.f};
    for (int frame{0}; frame < 6; ++frame) {
        solver.Step(Step);
        closest = std::min(closest, solver.GetPositions()[upper].y - solver.GetPositions()[lower].y);
    }
    // As on a floor: 18.8 cm at the least, of the 20 of two that touch, and 13.7 when the upper one is not found in that step.
    EXPECT_GT(closest, 0.17f);
}
