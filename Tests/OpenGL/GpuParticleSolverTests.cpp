// The solver on the GPU: it moves its particles as the one on the CPU does, which is tested against the physics (ParticleSolverTests).

#include "Support/GlmTesting.h"
#include "Support/LogTesting.h"
#include "Support/OpenGLTest.h"

#include "Physics/GpuParticleSolver.h"
#include "Physics/ParticleSolver.h"
#include "Platform/Paths.h"

#include <gmock/gmock.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using testing::IsEmpty;

namespace {

constexpr float Gravity{9.81f};

constexpr float Step{1.f / 60.f};

constexpr Plane Floor{.Normal = {0.f, 1.f, 0.f}, .Distance = 0.f};

// A single particle, on either solver. mass: 0 for a fixed one.
template<typename Solver>
uint32_t AddParticle(Solver& solver, const glm::vec3 position, const float mass, const float radius = 0.f) {
    const auto inverseMass{mass > 0.f ? 1.f / mass : 0.f};
    return solver.AddParticles({&position, 1}, {&inverseMass, 1}, {.Radius = radius}).First;
}

// A rod between two particles that are this far apart.
template<typename Solver>
ConstraintRange AddRod(Solver& solver, const uint32_t first, const uint32_t second, const float length, const float compliance = 0.f) {
    const DistanceConstraint constraint{.First = first, .Second = second, .RestLength = length, .Compliance = compliance};
    return solver.AddDistanceConstraints({&constraint, 1});
}

// A rope along +X from a fixed particle at position, as PhysicsSystem makes it: a kilogram shared by its particles.
template<typename Solver>
ParticleRange AddRope(Solver& solver, const glm::vec3 position, const uint32_t segments, const float radius = 0.f) {
    constexpr float segmentLength{0.1f};
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    std::vector<DistanceConstraint> constraints{};
    for (uint32_t i{0}; i <= segments; ++i) {
        positions.push_back(position + glm::vec3{segmentLength * static_cast<float>(i), 0.f, 0.f});
        inverseMasses.push_back(i == 0 ? 0.f : static_cast<float>(segments));
    }
    const auto particles{solver.AddParticles(positions, inverseMasses, {.Radius = radius})};
    for (uint32_t i{0}; i < segments; ++i) {
        constraints.push_back({.First = particles.First + i, .Second = particles.First + i + 1, .RestLength = segmentLength});
    }
    static_cast<void>(solver.AddDistanceConstraints(constraints));
    return particles;
}

// A square cloth that lies flat from position, linked as PhysicsSystem links it: along its sides, along the two diagonals of each
// square, and each particle with the second next one. arePinned: the two corners of its first row are fixed.
template<typename Solver>
ParticleRange AddCloth(Solver& solver, const glm::vec3 position, const uint32_t side, const bool arePinned, const float radius = 0.f) {
    constexpr float spacing{0.1f};
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    for (uint32_t row{0}; row < side; ++row) {
        for (uint32_t column{0}; column < side; ++column) {
            positions.push_back(position + glm::vec3{spacing * static_cast<float>(column), 0.f, spacing * static_cast<float>(row)});
            const auto isPin{arePinned && row == 0 && (column == 0 || column == side - 1)};
            inverseMasses.push_back(isPin ? 0.f : 100.f);
        }
    }
    const auto particles{solver.AddParticles(positions, inverseMasses, {.Radius = radius})};
    std::vector<DistanceConstraint> constraints{};
    const auto link{[&](const uint32_t row, const uint32_t column, const uint32_t otherRow, const uint32_t otherColumn) {
        if (otherRow < side && otherColumn < side) {
            const auto first{row * side + column};
            const auto second{otherRow * side + otherColumn};
            constraints.push_back({.First = particles.First + first, .Second = particles.First + second, .RestLength = glm::distance(positions[first], positions[second])});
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

class GpuParticleSolverTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        Log::Clear();
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        ASSERT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    }

    void TearDown() override {
        // Before the context goes.
        Solver.reset();
        OpenGLTest::TearDown();
    }

    // Does the same to the solver on the GPU and to the one on the CPU.
    template<typename Action>
    void OnBoth(const Action& action) {
        action(*Solver);
        action(Reference);
    }

    void Simulate(const float seconds) {
        for (auto steps{static_cast<int>(std::round(seconds / Step))}; steps > 0; --steps) {
            Solver->Step(Step);
            Reference.Step(Step);
        }
    }

    void SetSettings(const ParticleSolverSettings settings) {
        Solver->SetSettings(settings);
        Reference.SetSettings(settings);
    }

    // How far the particle of the GPU that is the furthest from the one of the CPU is from it.
    float LargestDifference() {
        const auto positions{Solver->ReadPositions()};
        const auto expected{Reference.GetPositions()};
        EXPECT_EQ(positions.size(), expected.size());
        auto largest{0.f};
        for (auto i{0uz}; i < std::min(positions.size(), expected.size()); ++i) {
            const auto difference{glm::distance(positions[i], expected[i])};
            // Not a number: larger than anything.
            largest = difference <= largest ? largest : difference;
        }
        return largest;
    }

    float LargestVelocityDifference() {
        const auto velocities{Solver->ReadVelocities()};
        const auto expected{Reference.GetVelocities()};
        EXPECT_EQ(velocities.size(), expected.size());
        auto largest{0.f};
        for (auto i{0uz}; i < std::min(velocities.size(), expected.size()); ++i) {
            const auto difference{glm::distance(velocities[i], expected[i])};
            largest = difference <= largest ? largest : difference;
        }
        return largest;
    }

    float Distance(const uint32_t first, const uint32_t second) {
        const auto positions{Solver->ReadPositions()};
        return glm::distance(positions[first], positions[second]);
    }

    std::unique_ptr<GpuParticleSolver> Solver{};

    // The same scene on the CPU: what the GPU is compared with.
    ParticleSolver Reference{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// The motion
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuParticleSolverTest, AFreeParticleFallsLikeABody) {
    if (!HasOpenGL()) { return; }
    const auto particle{AddParticle(*Solver, glm::vec3{0.f}, 1.f)};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    // As on the CPU: semi-implicit Euler falls a little faster than -g t^2 / 2, by 8 mm here.
    EXPECT_NEAR(Solver->ReadPositions()[particle].y, -Gravity / 2.f, 0.01f);
    EXPECT_NEAR(Solver->ReadVelocities()[particle].y, -Gravity, 2e-4f);
    EXPECT_EQ(Solver->ReadPositions()[particle].x, 0.f);
}

TEST_F(GpuParticleSolverTest, AnEmptySolverStepsAndReadsNothing) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    Solver->Step(Step);
    Solver->Translate({1.f, 2.f, 3.f});
    EXPECT_THAT(Solver->ReadPositions(), IsEmpty());
    EXPECT_THAT(Solver->ReadVelocities(), IsEmpty());
    EXPECT_EQ(Solver->GetDispatchCount(), 0u);
}

TEST_F(GpuParticleSolverTest, AFixedParticleDoesNotMove) {
    if (!HasOpenGL()) { return; }
    const auto anchor{AddParticle(*Solver, {1.f, 2.f, 3.f}, 0.f)};
    const auto weight{AddParticle(*Solver, {2.f, 2.f, 3.f}, 5.f)};
    static_cast<void>(AddRod(*Solver, anchor, weight, 1.f));
    Solver->SetVelocity(anchor, {10.f, 0.f, 0.f});
    for (int frame{0}; frame < 120; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_EQ(Solver->ReadPositions()[anchor], glm::vec3(1.f, 2.f, 3.f));
    EXPECT_EQ(Solver->ReadVelocities()[anchor], glm::vec3{0.f});
}

TEST_F(GpuParticleSolverTest, ARodKeepsItsLength) {
    if (!HasOpenGL()) { return; }
    const auto anchor{AddParticle(*Solver, glm::vec3{0.f}, 0.f)};
    // A pendulum let go horizontally.
    const auto bob{AddParticle(*Solver, {1.f, 0.f, 0.f}, 1.f)};
    static_cast<void>(AddRod(*Solver, anchor, bob, 1.f));
    for (int frame{0}; frame < 300; ++frame) {
        Solver->Step(Step);
        ASSERT_NEAR(Distance(anchor, bob), 1.f, 1e-5f) << "frame " << frame;
    }
}

TEST_F(GpuParticleSolverTest, NoTimeNoMotion) {
    if (!HasOpenGL()) { return; }
    const auto particle{AddParticle(*Solver, {1.f, 2.f, 3.f}, 1.f)};
    Solver->Step(0.f);
    Solver->SetSettings({.Substeps = 0});
    Solver->Step(Step);
    EXPECT_EQ(Solver->ReadPositions()[particle], glm::vec3(1.f, 2.f, 3.f));
}

TEST_F(GpuParticleSolverTest, ARopeMovesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) { static_cast<void>(AddRope(solver, glm::vec3{0.f}, 20)); });
    Simulate(1.f);
    // Measured: 5e-6 m. The two do the same sums, in a different order within a color.
    EXPECT_LT(LargestDifference(), 1e-4f);
    EXPECT_LT(LargestVelocityDifference(), 5e-3f);
    // It did swing: the comparison is not between two ropes that stayed where they were.
    EXPECT_LT(Solver->ReadPositions()[20].y, -1.f);
}

TEST_F(GpuParticleSolverTest, AClothMovesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) { static_cast<void>(AddCloth(solver, glm::vec3{0.f}, 21, true)); });
    EXPECT_EQ(Solver->GetConstraintColorCount(), Reference.GetConstraintColorCount());
    Simulate(1.f);
    EXPECT_LT(LargestDifference(), 1e-4f);
    EXPECT_LT(LargestVelocityDifference(), 5e-3f);
    EXPECT_LT(Solver->ReadPositions()[440].y, -1.f) << "its free edge fell";
}

TEST_F(GpuParticleSolverTest, ASpringIsAsSoftAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) {
        const auto anchor{AddParticle(solver, glm::vec3{0.f}, 0.f)};
        const auto weight{AddParticle(solver, {0.f, -1.f, 0.f}, 2.f)};
        static_cast<void>(AddRod(solver, anchor, weight, 1.f, 0.01f));
    });
    Simulate(1.f);
    EXPECT_LT(LargestDifference(), 1e-4f);
    // It hangs lower than a rod would: around m g compliance, 0.2 m.
    EXPECT_LT(Solver->ReadPositions()[1].y, -1.05f);
}

TEST_F(GpuParticleSolverTest, TheConstraintsBeyondTheColorsAreSolvedOneAfterTheOther) {
    if (!HasOpenGL()) { return; }
    // A hub that 100 rods move, each to a weight a meter from it: 63 colors, and the serial one for the other 37.
    SetSettings({.Gravity = glm::vec3{0.f}});
    OnBoth([](auto& solver) {
        const auto hub{AddParticle(solver, glm::vec3{0.f}, 1.f)};
        for (int i{0}; i < 100; ++i) {
            const auto angle{0.0628f * static_cast<float>(i)};
            const auto weight{AddParticle(solver, {std::cos(angle), std::sin(angle), 0.f}, 0.01f)};
            static_cast<void>(AddRod(solver, hub, weight, 1.f));
        }
        solver.SetVelocity(0, {1.f, 0.f, 0.f});
    });
    EXPECT_EQ(Solver->GetConstraintColorCount(), 64u);
    Simulate(0.5f);
    // Solved together, the 37 would each move the hub as if it was alone.
    EXPECT_LT(LargestDifference(), 1e-4f);
    // 10 substeps of: the hub, integrating, 63 colors, 37 constraints one by one, the velocities.
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * (1u + 63u + 37u + 1u));
}

// ---------------------------------------------------------------------------------------------------------------------
// The objects
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuParticleSolverTest, ARemovedObjectGivesItsPlaceToTheNextOne) {
    if (!HasOpenGL()) { return; }
    const auto first{AddRope(*Solver, glm::vec3{0.f}, 4)};
    const auto second{AddRope(*Solver, {0.f, 0.f, 1.f}, 4)};
    EXPECT_EQ(first.First, 0u);
    EXPECT_EQ(second.First, 5u);
    Solver->RemoveDistanceConstraints({.First = 0, .Count = 4});
    Solver->RemoveParticles(first);
    const auto third{AddRope(*Solver, {0.f, 0.f, 2.f}, 4)};
    EXPECT_EQ(third.First, 0u);
    EXPECT_EQ(Solver->ReadPositions()[0], glm::vec3(0.f, 0.f, 2.f));
}

TEST_F(GpuParticleSolverTest, RemovedParticlesStayStillAndRemovedConstraintsDoNothing) {
    if (!HasOpenGL()) { return; }
    const auto anchor{AddParticle(*Solver, glm::vec3{0.f}, 0.f)};
    const auto bob{AddParticle(*Solver, {1.f, 0.f, 0.f}, 1.f)};
    const auto rod{AddRod(*Solver, anchor, bob, 1.f)};
    const auto other{AddParticle(*Solver, {5.f, 0.f, 0.f}, 1.f)};
    Solver->Step(Step);
    Solver->RemoveDistanceConstraints(rod);
    Solver->RemoveParticles({.First = other, .Count = 1});
    const auto removedAt{Solver->ReadPositions()[other]};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_EQ(Solver->ReadPositions()[other], removedAt) << "no longer falling";
    EXPECT_EQ(Solver->ReadVelocities()[other], glm::vec3{0.f});
    EXPECT_GT(Distance(anchor, bob), 2.f) << "the bob fell away: nothing holds it";
}

TEST_F(GpuParticleSolverTest, GrowingKeepsTheMotion) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) { static_cast<void>(AddRope(solver, glm::vec3{0.f}, 10)); });
    Simulate(0.5f);
    // Many more than there is room for: the buffers are made again.
    OnBoth([](auto& solver) { static_cast<void>(AddCloth(solver, {0.f, 0.f, 5.f}, 15, true)); });
    Simulate(0.5f);
    EXPECT_LT(LargestDifference(), 1e-4f);
    EXPECT_LT(LargestVelocityDifference(), 5e-3f);
}

TEST_F(GpuParticleSolverTest, ConstraintsAddedAndRemovedBetweenTwoStepsAreTheOnesThatAreSolved) {
    if (!HasOpenGL()) { return; }
    const auto anchor{AddParticle(*Solver, glm::vec3{0.f}, 0.f)};
    const auto first{AddParticle(*Solver, {1.f, 0.f, 0.f}, 1.f)};
    const auto second{AddParticle(*Solver, {-1.f, 0.f, 0.f}, 1.f)};
    const auto firstRod{AddRod(*Solver, anchor, first, 1.f)};
    Solver->Step(Step);
    // The other one is held now, and this one let go.
    Solver->RemoveDistanceConstraints(firstRod);
    static_cast<void>(AddRod(*Solver, anchor, second, Distance(anchor, second)));
    const auto held{Distance(anchor, second)};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_NEAR(Distance(anchor, second), held, 1e-5f);
    EXPECT_GT(Distance(anchor, first), 2.f);
}

TEST_F(GpuParticleSolverTest, AStepIsAsManyDispatchesAsItsColorsHoweverManyTheObjects) {
    if (!HasOpenGL()) { return; }
    static_cast<void>(AddCloth(*Solver, glm::vec3{0.f}, 21, true));
    const auto colors{Solver->GetConstraintColorCount()};
    Solver->Step(Step);
    // In each of 10 substeps: integrating, a color after the other, the velocities.
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * (colors + 2u));
    for (int i{1}; i < 20; ++i) {
        static_cast<void>(AddCloth(*Solver, {0.f, 0.f, 5.f * static_cast<float>(i)}, 21, true));
    }
    Solver->Step(Step);
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * (colors + 2u));
}

// ---------------------------------------------------------------------------------------------------------------------
// The fixed particles that are moved
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuParticleSolverTest, AFixedParticleMovedDuringAStepPullsAtItsVelocity) {
    if (!HasOpenGL()) { return; }
    Solver->SetSettings({.Gravity = glm::vec3{0.f}});
    const auto anchor{AddParticle(*Solver, glm::vec3{0.f}, 0.f)};
    const auto bob{AddParticle(*Solver, {0.f, -1.f, 0.f}, 1.f)};
    static_cast<void>(AddRod(*Solver, anchor, bob, 1.f));
    // 10 cm up in a step: 6 m/s.
    Solver->MoveFixedParticle(anchor, {0.f, 0.1f, 0.f});
    Solver->Step(Step);
    EXPECT_EQ(Solver->ReadPositions()[anchor], glm::vec3(0.f, 0.1f, 0.f));
    // Carried along: it goes on at the velocity of the anchor. Put there at once, it would be jerked and stopped.
    EXPECT_NEAR(Solver->ReadVelocities()[bob].y, 0.1f / Step, 0.06f);
    EXPECT_NEAR(Distance(anchor, bob), 1.f, 1e-5f);
}

TEST_F(GpuParticleSolverTest, ARopeWhoseEndIsMovedAroundMovesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) { static_cast<void>(AddRope(solver, glm::vec3{0.f}, 20)); });
    for (int frame{1}; frame <= 60; ++frame) {
        const auto angle{0.1f * static_cast<float>(frame)};
        OnBoth([&](auto& solver) {
            solver.MoveFixedParticle(0, {std::sin(angle), 0.5f * (1.f - std::cos(angle)), 0.f});
            solver.Step(Step);
        });
    }
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_F(GpuParticleSolverTest, AFixedParticleThatStaysWhereItIsRunsNoShader) {
    if (!HasOpenGL()) { return; }
    static_cast<void>(AddRope(*Solver, {1.f, 2.f, 3.f}, 4));
    Solver->MoveFixedParticle(0, {1.f, 2.f, 3.f});
    Solver->Step(Step);
    // Integrating, the two colors of a rope, the velocities.
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * 4u);
    Solver->MoveFixedParticle(0, {1.f, 2.5f, 3.f});
    Solver->Step(Step);
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * 5u);
    // Where it went, it stays: the next step does not move it again.
    Solver->MoveFixedParticle(0, {1.f, 2.5f, 3.f});
    Solver->Step(Step);
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * 4u);
    EXPECT_EQ(Solver->ReadPositions()[0], glm::vec3(1.f, 2.5f, 3.f));
}

TEST_F(GpuParticleSolverTest, TranslatingKeepsTheMotion) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) { static_cast<void>(AddRope(solver, glm::vec3{0.f}, 10)); });
    Simulate(0.5f);
    OnBoth([](auto& solver) { solver.Translate({3.f, -2.f, 5.f}); });
    EXPECT_EQ(Solver->ReadPositions()[0], glm::vec3(3.f, -2.f, 5.f));
    Simulate(0.5f);
    EXPECT_LT(LargestDifference(), 1e-4f);
    EXPECT_LT(LargestVelocityDifference(), 5e-3f);
}

// ---------------------------------------------------------------------------------------------------------------------
// The planes
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuParticleSolverTest, ASphereRestsOnAPlane) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    const auto ball{AddParticle(*Solver, {0.f, 1.f, 0.f}, 1.f, 0.1f)};
    for (int frame{0}; frame < 180; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_NEAR(Solver->ReadPositions()[ball].y, 0.1f, 1e-4f);
    EXPECT_NEAR(glm::length(Solver->ReadVelocities()[ball]), 0.f, 1e-3f) << "at rest, not jittering";
}

TEST_F(GpuParticleSolverTest, AParticleWithoutARadiusGoesThroughThePlanes) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    const auto point{AddParticle(*Solver, {0.f, 1.f, 0.f}, 1.f)};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_LT(Solver->ReadPositions()[point].y, -3.f);
}

TEST_F(GpuParticleSolverTest, ASphereDoesNotGoThroughAPlaneAtAnySpeed) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    const auto ball{AddParticle(*Solver, {0.f, 1.f, 0.f}, 1.f, 0.1f)};
    Solver->SetVelocity(ball, {0.f, -500.f, 0.f});
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
        ASSERT_GE(Solver->ReadPositions()[ball].y, 0.1f - 1e-4f) << "frame " << frame;
    }
}

TEST_F(GpuParticleSolverTest, ASphereBouncesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    SetSettings({.Restitution = 0.5f});
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        static_cast<void>(AddParticle(solver, {0.f, 1.f, 0.f}, 1.f, 0.1f));
    });
    // Until it comes back up after the first bounce.
    auto highest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        Simulate(Step);
        if (frame > 30) {
            highest = std::max(highest, Solver->ReadPositions()[0].y - 0.1f);
        }
    }
    // It fell by 0.9 m: it comes back to the restitution squared of it.
    EXPECT_NEAR(highest, 0.9f * 0.25f, 0.02f);
    EXPECT_LT(LargestDifference(), 1e-4f);
    EXPECT_LT(LargestVelocityDifference(), 5e-3f);
}

TEST_F(GpuParticleSolverTest, AClothFallsOntoAFloorAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        static_cast<void>(AddCloth(solver, {0.f, 0.5f, 0.f}, 11, false, 0.02f));
    });
    Simulate(1.f);
    EXPECT_LT(LargestDifference(), 1e-4f);
    const auto positions{Solver->ReadPositions()};
    for (uint32_t i{0}; i < 121; ++i) {
        ASSERT_NEAR(positions[i].y, 0.02f, 1e-3f) << "particle " << i << " lies on the floor";
    }
}

TEST_F(GpuParticleSolverTest, APlaneThatRisesCarriesWhatRestsOnItAndThrowsItWhenItStops) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        static_cast<void>(AddParticle(solver, {0.f, 0.1f, 0.f}, 1.f, 0.1f));
    });
    Simulate(0.5f);

    // 3 m/s: 5 cm in each step.
    auto height{0.f};
    for (int frame{0}; frame < 30; ++frame) {
        height += 0.05f;
        OnBoth([&](auto& solver) { solver.MovePlane(0, {.Normal = {0.f, 1.f, 0.f}, .Distance = -height}); });
        Simulate(Step);
        ASSERT_NEAR(Solver->ReadPositions()[0].y, height + 0.1f, 2e-3f) << "frame " << frame;
    }
    EXPECT_NEAR(Solver->ReadVelocities()[0].y, 3.f, 0.05f);
    EXPECT_NEAR(Solver->GetPlanes()[0].Distance, -height, 1e-6f);

    // The plane stops, the ball goes on: as high as its speed takes it, v^2 / 2g.
    auto highest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        Simulate(Step);
        highest = std::max(highest, Solver->ReadPositions()[0].y - height - 0.1f);
    }
    EXPECT_NEAR(highest, 3.f * 3.f / (2.f * Gravity), 0.02f);
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_F(GpuParticleSolverTest, APlanePutAtOnceTakesOutWhatIsUnderItWithoutThrowingIt) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    const auto cloth{AddCloth(*Solver, {0.f, 0.02f, 0.f}, 11, false, 0.02f)};
    for (int frame{0}; frame < 30; ++frame) {
        Solver->Step(Step);
    }
    // 2 m higher, above the whole cloth.
    Solver->SetPlanes(std::vector{Plane{.Normal = {0.f, 1.f, 0.f}, .Distance = -2.f}});
    auto fastestUp{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
        for (const auto velocity : Solver->ReadVelocities()) {
            fastestUp = std::max(fastestUp, velocity.y);
        }
    }
    const auto positions{Solver->ReadPositions()};
    for (auto i{cloth.First}; i < cloth.First + cloth.Count; ++i) {
        ASSERT_NEAR(positions[i].y, 2.02f, 1e-3f) << "particle " << i;
    }
    // 2 m in a substep, counted as a motion, would be 1200 m/s.
    EXPECT_LT(fastestUp, 0.5f);
}

TEST_F(GpuParticleSolverTest, APlaneThatMovesWhileThereAreNoParticlesIsThereForTheOnesThatCome) {
    if (!HasOpenGL()) { return; }
    // 2 m higher in a step that has nothing to simulate.
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        solver.MovePlane(0, {.Normal = {0.f, 1.f, 0.f}, .Distance = -2.f});
    });
    Simulate(Step);
    EXPECT_EQ(Solver->GetPlanes()[0].Distance, -2.f);
    EXPECT_EQ(Reference.GetPlanes()[0].Distance, -2.f);

    // A sphere that is put on it rests there: were the plane still on its way, it would throw it at 120 m/s.
    OnBoth([](auto& solver) { static_cast<void>(AddParticle(solver, {0.f, 2.1f, 0.f}, 1.f, 0.1f)); });
    Simulate(0.5f);
    EXPECT_NEAR(Solver->ReadPositions()[0].y, 2.1f, 1e-3f);
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_F(GpuParticleSolverTest, APlaneThatTurnsLiftsWhatIsFurtherFromTheHingeFaster) {
    if (!HasOpenGL()) { return; }
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        // One object: its particles do not collide with each other, on the CPU either.
        const std::vector positions{glm::vec3{1.f, 0.1f, 0.f}, glm::vec3{3.f, 0.1f, 0.f}};
        const std::vector inverseMasses{1.f, 1.f};
        static_cast<void>(solver.AddParticles(positions, inverseMasses, {.Radius = 0.1f}));
    });
    Simulate(0.5f);
    // Around the Z axis, 0.3 radians each second: the side of +X goes up.
    constexpr float turnSpeed{0.3f};
    auto plane{Floor};
    for (int frame{1}; frame <= 20; ++frame) {
        const auto angle{turnSpeed * Step * static_cast<float>(frame)};
        plane = {.Normal = {-std::sin(angle), std::cos(angle), 0.f}, .Distance = 0.f};
        OnBoth([&](auto& solver) { solver.MovePlane(0, plane); });
        Simulate(Step);
    }
    const auto positions{Solver->ReadPositions()};
    const auto velocities{Solver->ReadVelocities()};
    for (const auto ball : {0u, 1u}) {
        EXPECT_NEAR(glm::dot(plane.Normal, positions[ball]), 0.1f, 2e-3f) << "on the plane";
        // As fast as the plane goes where the ball is.
        EXPECT_NEAR(glm::dot(plane.Normal, velocities[ball]), turnSpeed * positions[ball].x, 0.05f);
    }
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_F(GpuParticleSolverTest, ASphereBetweenTwoPlanesRestsOnBoth) {
    if (!HasOpenGL()) { return; }
    // A gutter: two planes at a right angle, that meet along the Z axis.
    const auto slope{std::sqrt(0.5f)};
    OnBoth([&](auto& solver) {
        solver.SetPlanes(std::vector{Plane{.Normal = {slope, slope, 0.f}, .Distance = 0.f}, Plane{.Normal = {-slope, slope, 0.f}, .Distance = 0.f}});
        static_cast<void>(AddParticle(solver, {0.3f, 1.f, 0.f}, 1.f, 0.1f));
    });
    Simulate(3.f);
    EXPECT_LT(LargestDifference(), 1e-4f);
    const auto position{Solver->ReadPositions()[0]};
    EXPECT_NEAR(position.x, 0.f, 2e-3f);
    // Touching both: its center is a radius from each.
    EXPECT_NEAR(position.y, 0.1f / slope, 2e-3f);
}

TEST_F(GpuParticleSolverTest, ASphereThatTouchesTwoPlanesAtOnceBouncesAndIsTakenOutAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    // A narrow gutter: its sides are 60 degrees from each other, so what one does to the sphere changes what the other sees.
    const auto gutter{[](const float height) {
        constexpr glm::vec3 left{0.5f, 0.8660254f, 0.f};
        constexpr glm::vec3 right{-0.5f, 0.8660254f, 0.f};
        return std::vector{Plane{.Normal = left, .Distance = -height * left.y}, Plane{.Normal = right, .Distance = -height * right.y}};
    }};
    SetSettings({.Restitution = 0.5f});
    OnBoth([&](auto& solver) {
        solver.SetPlanes(gutter(0.f));
        // In the middle: it reaches both sides in the same substep.
        static_cast<void>(AddParticle(solver, {0.f, 1.f, 0.f}, 1.f, 0.1f));
    });
    auto highest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        Simulate(Step);
        if (frame > 30) {
            highest = std::max(highest, Solver->ReadPositions()[0].y);
        }
        ASSERT_LT(LargestDifference(), 1e-4f) << "frame " << frame;
    }
    EXPECT_GT(highest, 0.25f) << "it bounced";

    // The gutter is put 2 m higher at once, with the sphere under both its sides.
    Simulate(2.f);
    OnBoth([&](auto& solver) { solver.SetPlanes(gutter(2.f)); });
    for (int frame{0}; frame < 30; ++frame) {
        Simulate(Step);
        ASSERT_LT(LargestDifference(), 1e-4f) << "frame " << frame;
        ASSERT_LT(LargestVelocityDifference(), 5e-3f) << "frame " << frame;
    }
    EXPECT_GT(Solver->ReadPositions()[0].y, 2.f);
}

TEST_F(GpuParticleSolverTest, TranslatingMovesThePlanesWithTheParticles) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    const auto ball{AddParticle(*Solver, {0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    for (int frame{0}; frame < 30; ++frame) {
        Solver->Step(Step);
    }
    Solver->Translate({1.f, 50.f, 0.f});
    for (int frame{0}; frame < 30; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[ball], glm::vec3(1.f, 50.1f, 0.f), 1e-3f);
    EXPECT_NEAR(glm::length(Solver->ReadVelocities()[ball]), 0.f, 1e-3f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Where the particles were before the last step, for who draws them between there and where they are
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuParticleSolverTest, WhereTheParticlesWereBeforeTheLastStepIsKept) {
    if (!HasOpenGL()) { return; }
    static_cast<void>(AddRope(*Solver, {0.f, 0.f, 0.f}, 8));
    // Nothing before: where they are.
    EXPECT_TRUE(std::ranges::equal(Solver->ReadPreviousPositions(), Solver->ReadPositions()));
    for (int step{0}; step < 10; ++step) {
        Solver->Step(Step);
    }
    const std::vector<glm::vec3> before{Solver->ReadPositions().begin(), Solver->ReadPositions().end()};
    Solver->Step(Step);
    EXPECT_TRUE(std::ranges::equal(Solver->ReadPreviousPositions(), before));
    EXPECT_LT(Solver->ReadPositions()[8].y, before[8].y) << "and they went on";

    // In buffers of the GPU, for who draws them without reading them back.
    EXPECT_NE(Solver->GetPositionBuffer(), 0u);
    EXPECT_NE(Solver->GetPreviousPositionBuffer(), 0u);
    EXPECT_NE(Solver->GetPositionBuffer(), Solver->GetPreviousPositionBuffer());
}

TEST_F(GpuParticleSolverTest, AddingParticlesKeepsWhereTheOthersWere) {
    if (!HasOpenGL()) { return; }
    // Whether the CPU already knows where the particles were, or they are only on the GPU.
    for (const auto wereRead : {false, true}) {
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        static_cast<void>(AddRope(*Solver, {0.f, 0.f, 0.f}, 8));
        for (int step{0}; step < 10; ++step) {
            Solver->Step(Step);
        }
        const std::vector<glm::vec3> before{Solver->ReadPositions().begin(), Solver->ReadPositions().end()};
        Solver->Step(Step);
        if (wereRead) {
            static_cast<void>(Solver->ReadPreviousPositions());
        }

        const auto places{Solver->GetParticleCount()};
        const auto cloth{AddCloth(*Solver, {5.f, 0.f, 0.f}, 40, true)};
        ASSERT_GT(Solver->GetParticleCount(), places) << "the buffers grew";
        const auto previous{Solver->ReadPreviousPositions()};
        for (auto i{0uz}; i < 9; ++i) {
            EXPECT_EQ(previous[i], before[i]) << "particle " << i << (wereRead ? ", read" : ", not read");
        }
        // Nothing before for the new ones: where they are.
        EXPECT_EQ(previous[cloth.First], glm::vec3(5.f, 0.f, 0.f));
        EXPECT_EQ(previous[cloth.First + cloth.Count - 1], Solver->ReadPositions()[cloth.First + cloth.Count - 1]);
    }
}

TEST_F(GpuParticleSolverTest, TranslatingMovesWhereTheParticlesWere) {
    if (!HasOpenGL()) { return; }
    static_cast<void>(AddRope(*Solver, {0.f, 0.f, 0.f}, 8));
    for (int step{0}; step < 10; ++step) {
        Solver->Step(Step);
    }
    const std::vector<glm::vec3> before{Solver->ReadPositions().begin(), Solver->ReadPositions().end()};
    Solver->Step(Step);

    const glm::vec3 offset{3.f, -40.f, 2.f};
    Solver->Translate(offset);
    const auto previous{Solver->ReadPreviousPositions()};
    for (auto i{0uz}; i < 9; ++i) {
        EXPECT_EQ(previous[i], before[i] + offset) << "particle " << i;
    }
}

TEST_F(GpuParticleSolverTest, AfterAStepThatMovesNothingTheParticlesWereWhereTheyAre) {
    if (!HasOpenGL()) { return; }
    static_cast<void>(AddRope(*Solver, {0.f, 0.f, 0.f}, 8));
    for (int step{0}; step < 10; ++step) {
        Solver->Step(Step);
    }
    // Paused: drawn between where they were and where they are, they would still move with the frames.
    Solver->SetSettings({.Substeps = 0});
    Solver->Step(Step);
    EXPECT_TRUE(std::ranges::equal(Solver->ReadPreviousPositions(), Solver->ReadPositions()));
}
