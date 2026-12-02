// The solver against the physics it simulates: falling bodies, rods, springs, momentum.

#include "Support/GlmTesting.h"

#include "Physics/ParticleSolver.h"

#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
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
