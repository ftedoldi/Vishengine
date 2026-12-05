// The solver on the GPU: it moves its particles as the one on the CPU does, which is tested against the physics (ParticleSolverTests).

#include "Support/GlmTesting.h"
#include "Support/LogTesting.h"
#include "Support/OpenGLTest.h"

#include "Physics/Gpu/GpuParticleSolver.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Physics/Particles/ParticleConstants.h"
#include "Physics/Colliders/TriangleBvh.h"
#include "Platform/Paths.h"

#include <gmock/gmock.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <random>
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

TEST_F(GpuParticleSolverTest, ParticlesThatAreCarriedMoveAsAWholeWithTheirVelocitiesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    SetSettings({.Gravity = glm::vec3{0.f}});
    // Two ropes: the second one is carried, a quarter of a turn around Z about its fixed end and then 3 m along Z.
    const auto turn{glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f})};
    OnBoth([&](auto& solver) {
        static_cast<void>(AddRope(solver, glm::vec3{0.f}, 4));
        const auto carried{AddRope(solver, {0.f, 0.f, 1.f}, 4)};
        solver.SetVelocity(carried.First + 4, {1.f, 0.f, 0.f});
        solver.SetVelocity(2, {1.f, 0.f, 0.f});
        solver.CarryParticles(carried, {0.f, 0.f, 1.f}, turn, {0.f, 0.f, 3.f});
    });
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[5], glm::vec3(0.f, 0.f, 4.f), 1e-6f);
    EXPECT_LT(LargestDifference(), 1e-6f);
    EXPECT_VEC3_NEAR(Solver->ReadVelocities()[9], glm::vec3(0.f, 1.f, 0.f), 1e-6f) << "turned with it";
    EXPECT_VEC3_NEAR(Solver->ReadVelocities()[2], glm::vec3(1.f, 0.f, 0.f), 1e-6f) << "of the other rope";
    // Its fixed end is moved from where it was carried to, and the rest follows as on the CPU.
    for (int frame{1}; frame <= 30; ++frame) {
        OnBoth([&](auto& solver) {
            solver.MoveFixedParticle(5, {0.f, 0.01f * static_cast<float>(frame), 4.f});
            solver.Step(Step);
        });
    }
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[5], glm::vec3(0.f, 0.3f, 4.f), 1e-6f);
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

// ---------------------------------------------------------------------------------------------------------------------
// The contacts between particles
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr float BlockRadius{0.1f};

constexpr float BlockMass{0.05f};

constexpr ParticleSolverSettings WithoutGravity{.Gravity = glm::vec3{0.f}};

// A block of spheres that collide with everything around center, on either solver: sphere (x, y, z) is the one at
// x * counts.y * counts.z + y * counts.z + z.
template<typename Solver>
ParticleRange AddBlock(Solver& solver, const glm::vec3 center, const glm::uvec3 counts, const float spacing = 0.22f) {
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

float FastestSpeed(const GpuParticleSolver& solver, const ParticleRange range) {
    const auto velocities{solver.ReadVelocities()};
    auto fastest{0.f};
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        fastest = std::max(fastest, glm::length(velocities[i]));
    }
    return fastest;
}

float FastestUp(const GpuParticleSolver& solver, const ParticleRange range) {
    const auto velocities{solver.ReadVelocities()};
    auto fastest{0.f};
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        fastest = std::max(fastest, velocities[i].y);
    }
    return fastest;
}

// The distance between the two spheres of the range that are the closest.
float ClosestTwo(GpuParticleSolver& solver, const ParticleRange range) {
    const auto positions{solver.ReadPositions()};
    auto closest{1e9f};
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        for (auto j{i + 1}; j < range.First + range.Count; ++j) {
            closest = std::min(closest, glm::distance(positions[i], positions[j]));
        }
    }
    return closest;
}

}

TEST_F(GpuParticleSolverTest, TwoOverlappingSpheresArePushedApartAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    OnBoth([](auto& solver) {
        static_cast<void>(AddParticle(solver, {0.f, 0.f, 0.f}, 1.f, 0.5f));
        static_cast<void>(AddParticle(solver, {0.6f, 0.f, 0.f}, 3.f, 0.5f));
    });
    Simulate(Step);
    EXPECT_NEAR(Distance(0, 1), 1.f, 1e-5f);
    const auto positions{Solver->ReadPositions()};
    // Weighed by their masses: the center of mass stays.
    EXPECT_NEAR(positions[0].x * 1.f + positions[1].x * 3.f, 0.6f * 3.f, 1e-5f);
    // Without the pass on the velocities, 40 cm of overlap in a substep of 1/600 s: 240 m/s apart.
    EXPECT_VEC3_NEAR(Solver->ReadVelocities()[0], glm::vec3{0.f}, 1e-4f);
    EXPECT_VEC3_NEAR(Solver->ReadVelocities()[1], glm::vec3{0.f}, 1e-4f);
    EXPECT_LT(LargestDifference(), 1e-5f);
}

TEST_F(GpuParticleSolverTest, AHeadOnCollisionGoesAsOnTheCpuAndKeepsTheMomentum) {
    if (!HasOpenGL()) { return; }
    for (const auto restitution : {0.f, 0.8f}) {
        SCOPED_TRACE(restitution);
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        Reference = ParticleSolver{};
        SetSettings({.Gravity = glm::vec3{0.f}, .Restitution = restitution});
        OnBoth([](auto& solver) {
            const auto left{AddParticle(solver, {-1.f, 0.f, 0.f}, 1.f, 0.2f)};
            const auto right{AddParticle(solver, {1.f, 0.05f, 0.f}, 2.f, 0.2f)};
            solver.SetVelocity(left, {3.f, 0.f, 0.f});
            solver.SetVelocity(right, {-1.f, 0.f, 0.f});
        });
        for (int frame{0}; frame < 60; ++frame) {
            Simulate(Step);
            ASSERT_GE(Distance(0, 1), 0.4f - 1e-4f) << "frame " << frame;
        }
        const auto velocities{Solver->ReadVelocities()};
        EXPECT_VEC3_NEAR(velocities[0] * 1.f + velocities[1] * 2.f, glm::vec3(1.f, 0.f, 0.f), 1e-4f);
        // A contact between two particles alone is the same on the two: only the rounding differs.
        EXPECT_LT(LargestDifference(), 1e-3f);
        EXPECT_LT(LargestVelocityDifference(), 1e-3f);
    }
}

TEST_F(GpuParticleSolverTest, TwoSpheresThatOverlapAndGoApartGoOnAsTheyWere) {
    if (!HasOpenGL()) { return; }
    // Taken out of each other, which neither adds to what they were doing nor stops it.
    SetSettings(WithoutGravity);
    OnBoth([](auto& solver) {
        const auto left{AddParticle(solver, {0.f, 0.f, 0.f}, 1.f, 0.2f)};
        const auto right{AddParticle(solver, {0.3f, 0.f, 0.f}, 1.f, 0.2f)};
        solver.SetVelocity(left, {-0.25f, 0.f, 0.f});
        solver.SetVelocity(right, {0.25f, 0.f, 0.f});
    });
    Simulate(Step);
    EXPECT_GE(Distance(0, 1), 0.4f - 1e-5f);
    const auto velocities{Solver->ReadVelocities()};
    EXPECT_VEC3_NEAR(velocities[0], glm::vec3(-0.25f, 0.f, 0.f), 1e-4f);
    EXPECT_VEC3_NEAR(velocities[1], glm::vec3(0.25f, 0.f, 0.f), 1e-4f);
    EXPECT_LT(LargestDifference(), 1e-5f);
}

TEST_F(GpuParticleSolverTest, ASphereThatAnotherPushesIntoTheFloorIsStoppedByIt) {
    if (!HasOpenGL()) { return; }
    // The lower one does not touch the floor until the upper one, which overlaps it, pushes it down: the floor then stops it,
    // and the two end where two that lie on each other are.
    Solver->SetPlanes(std::vector{Floor});
    const auto lower{AddParticle(*Solver, {0.f, 0.105f, 0.f}, 1.f, 0.1f)};
    const auto upper{AddParticle(*Solver, {0.f, 0.25f, 0.f}, 1.f, 0.1f)};
    auto fastestDown{0.f};
    auto fastestUp{0.f};
    for (int frame{0}; frame < 30; ++frame) {
        Solver->Step(Step);
        ASSERT_GE(Solver->ReadPositions()[lower].y, 0.1f - 1e-4f) << "frame " << frame;
        const auto velocities{Solver->ReadVelocities()};
        fastestDown = std::min(fastestDown, velocities[lower].y);
        fastestUp = std::max(fastestUp, velocities[upper].y);
    }
    // Measured: the lower one never goes down at the end of a step, the upper one goes up at 0.7 m/s at the most.
    EXPECT_GT(fastestDown, -0.01f) << "the floor sets the speed of what is pushed into it";
    EXPECT_LT(fastestUp, 1.5f) << "taken out, not thrown";
    EXPECT_NEAR(Solver->ReadPositions()[lower].y, 0.1f, 1e-3f);
    EXPECT_NEAR(Solver->ReadPositions()[upper].y, 0.3f, 2e-3f);
}

TEST_F(GpuParticleSolverTest, TheParticlesOfAnObjectDoNotCollideWithEachOther) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    // Thicker than its segments are long: the spheres of neighbours overlap.
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.1f, 0.f, 0.f}, glm::vec3{0.2f, 0.f, 0.f}};
    const auto rope{Solver->AddParticles(positions, std::vector<float>(3, 1.f), {.Radius = 0.1f})};
    // And another object, far away: the contacts are looked for.
    static_cast<void>(AddParticle(*Solver, {50.f, 0.f, 0.f}, 1.f, 0.1f));
    ASSERT_TRUE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    for (uint32_t i{0}; i < 3; ++i) {
        EXPECT_EQ(Solver->ReadPositions()[rope.First + i], positions[i]);
    }

    // Nor when the solver makes room for many more particles: they are still of that object.
    static_cast<void>(Solver->AddParticles(std::vector<glm::vec3>(5000, glm::vec3{500.f}), std::vector<float>(5000, 0.f)));
    Solver->Step(Step);
    for (uint32_t i{0}; i < 3; ++i) {
        EXPECT_EQ(Solver->ReadPositions()[rope.First + i], positions[i]);
    }
}

TEST_F(GpuParticleSolverTest, TwoObjectsCollideWithEachOther) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    const std::vector first{glm::vec3{0.f}, glm::vec3{0.1f, 0.f, 0.f}};
    const std::vector second{glm::vec3{0.f, 0.15f, 0.f}, glm::vec3{0.1f, 0.15f, 0.f}};
    const auto a{Solver->AddParticles(first, std::vector<float>(2, 1.f), {.Radius = 0.1f})};
    const auto b{Solver->AddParticles(second, std::vector<float>(2, 1.f), {.Radius = 0.1f})};
    Solver->Step(Step);
    // Each particle touches the two of the other object, which at the first substep push as if each was alone: a little further
    // than they touch (measured: 21.6 cm).
    EXPECT_GE(Distance(a.First, b.First), 0.2f - 1e-4f);
    EXPECT_LT(Distance(a.First, b.First), 0.22f) << "and not thrown";
}

TEST_F(GpuParticleSolverTest, RemovedParticlesDoNotCollide) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    const auto kept{AddParticle(*Solver, {0.f, 0.f, 0.f}, 1.f, 0.5f)};
    const auto removed{AddParticle(*Solver, {0.6f, 0.f, 0.f}, 1.f, 0.5f)};
    static_cast<void>(AddParticle(*Solver, {50.f, 0.f, 0.f}, 1.f, 0.5f));
    Solver->RemoveParticles({removed, 1});
    ASSERT_TRUE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    EXPECT_EQ(Solver->ReadPositions()[kept], glm::vec3{0.f});
}

TEST_F(GpuParticleSolverTest, WhatTakesThePlaceOfARemovedObjectCollidesAsItIsToldTo) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    // Two spheres that collide with everything, then in their places two of an object, which do not collide with each other.
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.15f, 0.f, 0.f}};
    const auto loose{Solver->AddParticles(positions, std::vector<float>(2, 1.f), {.Radius = 0.1f, .WithEachOther = true})};
    Solver->Step(Step);
    EXPECT_NEAR(Distance(loose.First, loose.First + 1), 0.2f, 1e-4f);
    Solver->RemoveParticles(loose);
    const auto object{Solver->AddParticles(positions, std::vector<float>(2, 1.f), {.Radius = 0.1f})};
    ASSERT_EQ(object.First, loose.First);
    static_cast<void>(AddParticle(*Solver, {50.f, 0.f, 0.f}, 1.f, 0.1f));
    ASSERT_TRUE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    EXPECT_NEAR(Distance(object.First, object.First + 1), 0.15f, 1e-6f);
}

TEST_F(GpuParticleSolverTest, TwoSpheresInTheSamePlaceAreTakenApart) {
    if (!HasOpenGL()) { return; }
    // Where a plane that is put over a pile leaves the spheres of each of its columns.
    Solver->SetPlanes(std::vector{Floor});
    const auto first{AddParticle(*Solver, {0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    const auto second{AddParticle(*Solver, {0.f, 0.1f, 0.f}, 1.f, 0.1f)};
    auto fastest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
        const auto velocities{Solver->ReadVelocities()};
        fastest = std::max({fastest, glm::length(velocities[first]), glm::length(velocities[second])});
    }
    EXPECT_GE(Distance(first, second), 0.2f - 1e-3f);
    // Measured: 0.96 m/s.
    EXPECT_LT(fastest, 1.5f) << "and not thrown";
}

TEST_F(GpuParticleSolverTest, ASphereRestsOnAFixedOneOfAnotherSize) {
    if (!HasOpenGL()) { return; }
    const auto rock{AddParticle(*Solver, {0.f, 0.f, 0.f}, 0.f, 1.f)};
    const auto ball{AddParticle(*Solver, {0.f, 1.5f, 0.f}, 1.f, 0.05f)};
    for (int frame{0}; frame < 120; ++frame) {
        Solver->Step(Step);
    }
    // At the sum of their radii: the cells of the grid are as large as the largest.
    EXPECT_NEAR(Solver->ReadPositions()[ball].y, 1.05f, 1e-3f);
    EXPECT_EQ(Solver->ReadPositions()[rock], glm::vec3{0.f});
    EXPECT_LT(glm::length(Solver->ReadVelocities()[ball]), 1e-2f);
}

TEST_F(GpuParticleSolverTest, APileOfSpheresDoesNotSinkIntoItselfNorIntoTheFloor) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    constexpr float radius{0.1f};
    std::vector<glm::vec3> positions{};
    for (int x{0}; x < 5; ++x) {
        for (int y{0}; y < 5; ++y) {
            for (int z{0}; z < 5; ++z) {
                positions.emplace_back(static_cast<float>(x) * 0.21f, 0.5f + static_cast<float>(y) * 0.21f, static_cast<float>(z) * 0.21f);
            }
        }
    }
    const auto pile{Solver->AddParticles(positions, std::vector<float>(positions.size(), 10.f), {.Radius = radius, .WithEachOther = true})};
    for (int frame{0}; frame < 180; ++frame) {
        Solver->Step(Step);
    }
    for (const auto position : Solver->ReadPositions().subspan(pile.First, pile.Count)) {
        ASSERT_GE(position.y, radius - 1e-3f) << "in the floor";
    }
    // Pushed all at once, the contacts of a pile are not exact: they must stay close. Measured: 19.97 cm.
    EXPECT_GE(ClosestTwo(*Solver, pile), 2.f * radius * 0.99f);
    EXPECT_LT(FastestSpeed(*Solver, pile), 0.01f) << "at rest";
}

TEST_F(GpuParticleSolverTest, ATallColumnRestsOnItsOwnWeight) {
    if (!HasOpenGL()) { return; }
    // What holds each sphere up is the little by which the sphere under it pushes more than the one above it, however much the
    // two push: that must count as a motion, or the column sinks into itself (measured: its top at 2.16 m of 3.9 after 5 s, when
    // each push counted on its own, up to the limit of the solver on the CPU).
    Solver->SetPlanes(std::vector{Floor});
    const auto column{AddBlock(*Solver, {0.f, 2.f, 0.f}, {1, 20, 1}, 2.f * BlockRadius)};
    for (int frame{0}; frame < 300; ++frame) {
        Solver->Step(Step);
    }
    // Measured: 3.885 m, and 3.894 on the CPU. Softer: each sphere lies a little into the one under it, the more the taller the
    // column.
    EXPECT_NEAR(Solver->ReadPositions()[column.First + 19].y, BlockRadius * 39.f, 0.03f);
    // Measured: 0.08 m/s, of spheres that stay where they are, and 0.05 on the CPU.
    EXPECT_LT(FastestSpeed(*Solver, column), 0.15f);
}

TEST_F(GpuParticleSolverTest, AColumnOfFiftySpheresStands) {
    if (!HasOpenGL()) { return; }
    // On the CPU it sinks into itself: its top is at 7.5 m of 9.9 after 5 s (measured). Here it goes up and down by a few
    // centimeters for a while, between 9.72 and 9.86.
    Solver->SetPlanes(std::vector{Floor});
    const auto column{AddBlock(*Solver, {0.f, 5.f, 0.f}, {1, 50, 1}, 2.f * BlockRadius)};
    for (int frame{0}; frame < 300; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_NEAR(Solver->ReadPositions()[column.First + 49].y, BlockRadius * 99.f, 0.3f);
    const auto positions{Solver->ReadPositions()};
    for (auto i{column.First}; i + 1 < column.First + column.Count; ++i) {
        ASSERT_GT(positions[i + 1].y - positions[i].y, 2.f * BlockRadius * 0.9f) << "sphere " << i;
    }
}

TEST_F(GpuParticleSolverTest, AColumnThatLandsDoesNotGoThroughItself) {
    if (!HasOpenGL()) { return; }
    // 3.3 cm in a substep: less than a sphere, or the contacts would not be found (see the class).
    Solver->SetPlanes(std::vector{Floor});
    const auto column{AddBlock(*Solver, {0.f, 3.f, 0.f}, {1, 8, 1})};
    for (auto i{column.First}; i < column.First + column.Count; ++i) {
        Solver->SetVelocity(i, {0.f, -20.f, 0.f});
    }
    auto closest{1.f};
    for (int frame{0}; frame < 180; ++frame) {
        Solver->Step(Step);
        const auto positions{Solver->ReadPositions()};
        for (auto i{column.First}; i + 1 < column.First + column.Count; ++i) {
            closest = std::min(closest, positions[i + 1].y - positions[i].y);
        }
    }
    // Each one above the one before it at every step: 5.3 cm at the least (measured), of the 20 of two that touch, and 9.6 on the
    // CPU. The floor stops the first sphere, which stops the one behind it only in the substep after, and so on up the column.
    EXPECT_GT(closest, 0.03f);
    for (uint32_t i{0}; i < column.Count; ++i) {
        EXPECT_NEAR(Solver->ReadPositions()[column.First + i].y, BlockRadius * (1.f + 2.f * static_cast<float>(i)), 0.01f) << i;
    }
}

TEST_F(GpuParticleSolverTest, WhatAnImpactLeavesOverlappingIsNotThrownBack) {
    if (!HasOpenGL()) { return; }
    // A column at rest on the floor, hit from above at 36 m/s: 6 cm in a substep, which the spheres under it cannot make room for.
    // Being taken out of each other afterwards is not a motion: counted as one, it throws them back up.
    Solver->SetPlanes(std::vector{Floor});
    const auto column{AddBlock(*Solver, {0.f, 0.6f, 0.f}, {1, 6, 1}, 2.f * BlockRadius)};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    ASSERT_LT(FastestSpeed(*Solver, column), 0.05f);
    const auto hammer{AddParticle(*Solver, {0.f, 3.f, 0.f}, BlockMass, BlockRadius)};
    Solver->SetVelocity(hammer, {0.f, -36.f, 0.f});

    auto fastestUp{0.f};
    for (int frame{0}; frame < 120; ++frame) {
        Solver->Step(Step);
        fastestUp = std::max({fastestUp, FastestUp(*Solver, column), Solver->ReadVelocities()[hammer].y});
    }
    // Measured: 2.3 m/s, and 1.4 on the CPU.
    EXPECT_LT(fastestUp, 3.f);
    EXPECT_LT(FastestSpeed(*Solver, column), 0.05f) << "at rest again";
    EXPECT_NEAR(Solver->ReadPositions()[hammer].y, BlockRadius * 13.f, 0.02f) << "on top of the column";
}

TEST_F(GpuParticleSolverTest, ContactsNeverAddEnergy) {
    if (!HasOpenGL()) { return; }
    // A pile that is not in order, so that the impacts push sideways too. Energy only leaves through the impacts that do not
    // bounce: if it grew, the contacts would be pushing harder than they are pushed, and the pile would sooner or later explode.
    Solver->SetPlanes(std::vector{Floor});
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
    const auto pile{Solver->AddParticles(positions, std::vector<float>(positions.size(), 1.f / mass), {.Radius = 0.1f, .WithEachOther = true})};
    const auto energy{[&] {
        const auto velocities{Solver->ReadVelocities()};
        const auto where{Solver->ReadPositions()};
        auto total{0.f};
        for (auto i{pile.First}; i < pile.First + pile.Count; ++i) {
            total += mass * (0.5f * glm::dot(velocities[i], velocities[i]) + 9.81f * where[i].y);
        }
        return total;
    }};
    const auto start{energy()};
    for (int frame{0}; frame < 240; ++frame) {
        Solver->Step(Step);
        ASSERT_LE(energy(), start * 1.001f) << "frame " << frame;
    }
    EXPECT_LT(energy(), start * 0.5f) << "the impacts took energy away";
}

TEST_F(GpuParticleSolverTest, TheContactsOfManyParticlesAtOnceDoNotChangeTheMomentum) {
    if (!HasOpenGL()) { return; }
    // A cloud that falls into itself, with nothing else: each sphere touches several, of other masses.
    SetSettings(WithoutGravity);
    std::mt19937 random{5};
    std::uniform_real_distribution<float> spread{-1.f, 1.f};
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    for (int i{0}; i < 300; ++i) {
        positions.emplace_back(spread(random), spread(random), spread(random));
        inverseMasses.push_back(1.f + static_cast<float>(i % 4));
    }
    const auto cloud{Solver->AddParticles(positions, inverseMasses, {.Radius = 0.1f, .WithEachOther = true})};
    for (auto i{cloud.First}; i < cloud.First + cloud.Count; ++i) {
        Solver->SetVelocity(i, -3.f * positions[i - cloud.First] + glm::vec3{0.5f, 0.f, 0.f});
    }
    const auto momentum{[&] {
        const auto velocities{Solver->ReadVelocities()};
        glm::vec3 total{0.f};
        for (auto i{cloud.First}; i < cloud.First + cloud.Count; ++i) {
            total += velocities[i] / inverseMasses[i - cloud.First];
        }
        return total;
    }};
    const auto before{momentum()};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    // 70 kg m/s along X. Measured: it changes by 1e-4.
    EXPECT_VEC3_NEAR(momentum(), before, 1e-3f);
    EXPECT_GT(ClosestTwo(*Solver, cloud), 0.15f) << "they did touch, and are out of each other";
}

// How many spheres a large one is hit by at once, in the test below: as many as the particles that a particle lists for the
// shader that sets the velocities (MaxListedTouches of ParticleMoved.glsl), one more, for which that shader looks for them again,
// and many more.
class GpuManyTouches : public GpuParticleSolverTest, public testing::WithParamInterface<uint32_t> {};

TEST_P(GpuManyTouches, ASphereHitByManyAtOnceIsPushedByAllOfThemAndTheMomentumIsKept) {
    if (!HasOpenGL()) { return; }
    // They bounce, and go on pushing: what sets the speeds along the contacts, which is what goes through the particles that
    // were touched again, then has the most to do.
    SetSettings({.Gravity = glm::vec3{0.f}, .Restitution = 0.5f});
    // A light sphere of half a meter, and small heavy ones all over its upper half, half a centimeter from it and far from each
    // other, that come at it together at 2 m/s: they touch it in the same substep, the second (3.3 mm in each).
    const auto count{GetParam()};
    constexpr auto smallMass{20.f};
    const auto large{Solver->AddParticles(std::vector{glm::vec3{0.f}}, std::vector{1.f}, {.Radius = 0.5f, .WithEachOther = true})};
    std::vector<glm::vec3> directions{};
    for (uint32_t i{0}; i < count; ++i) {
        const auto height{1.f - (static_cast<float>(i) + 0.5f) / static_cast<float>(count)};
        const auto angle{2.39996f * static_cast<float>(i)};
        const auto around{std::sqrt(1.f - height * height)};
        directions.emplace_back(around * std::cos(angle), height, around * std::sin(angle));
    }
    std::vector<glm::vec3> positions{};
    for (const auto direction : directions) {
        positions.push_back(direction * 0.555f);
    }
    const auto small{Solver->AddParticles(positions, std::vector<float>(count, 1.f / smallMass), {.Radius = 0.05f, .WithEachOther = true})};
    glm::vec3 momentum{0.f};
    for (uint32_t i{0}; i < count; ++i) {
        Solver->SetVelocity(small.First + i, -2.f * directions[i]);
        momentum -= smallMass * 2.f * directions[i];
    }
    for (int frame{0}; frame < 3; ++frame) {
        Solver->Step(Step);
    }
    const auto velocities{Solver->ReadVelocities()};
    glm::vec3 momentumAfter{velocities[large.First]};
    for (uint32_t i{0}; i < count; ++i) {
        momentumAfter += smallMass * velocities[small.First + i];
    }
    // 320 to 800 kg m/s, downwards. What each small sphere loses the large one gets: were one of its contacts left out when its
    // speeds are set, or counted twice, the two would not match (measured without the ones beyond the list: 28 kg m/s more).
    EXPECT_VEC3_NEAR(momentumAfter, momentum, 1e-2f);
    // Where it goes is not checked: hit by 16 it goes down at 6.6 m/s, but hit by 40 it is thrown up at 112, each pushing it in
    // the substep they meet it as if it was the only one (see FindCrowding() of ParticlePairs.glsl: how crowded its contacts
    // are is known from the substep before, when it had none).
    EXPECT_GT(glm::length(velocities[large.First]), 1.f) << "it was hit";
}

INSTANTIATE_TEST_SUITE_P(Counts, GpuManyTouches, testing::Values(16u, 17u, 40u));

TEST_F(GpuParticleSolverTest, EachContactIsFoundOnceWhateverTheSlotsOfTheCellsAround) {
    if (!HasOpenGL()) { return; }
    // Pairs of spheres that overlap, each pair far from the others, anywhere: the cells around some of them share a slot, and
    // what is in it must not be found twice. Found once, a pair alone is taken apart exactly.
    SetSettings(WithoutGravity);
    std::mt19937 random{3};
    std::uniform_real_distribution<float> spread{-200.f, 200.f};
    std::vector<uint32_t> firsts{};
    for (int pair{0}; pair < 400; ++pair) {
        const glm::vec3 center{spread(random), spread(random), spread(random)};
        firsts.push_back(AddParticle(*Solver, center, 1.f, 0.1f));
        static_cast<void>(AddParticle(*Solver, center + glm::vec3{0.07f, 0.05f, -0.06f}, 1.f, 0.1f));
    }
    Solver->Step(Step);
    for (const auto first : firsts) {
        ASSERT_NEAR(Distance(first, first + 1), 0.2f, 1e-5f) << "pair " << first / 2;
    }
}

TEST_F(GpuParticleSolverTest, AParticleWithoutARadiusGoesThroughTheOthers) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    const auto ball{AddParticle(*Solver, {0.f, 0.f, 0.f}, 1.f, 0.1f)};
    const auto point{AddParticle(*Solver, {0.05f, 0.f, 0.f}, 1.f)};
    // And what the ball could touch.
    static_cast<void>(AddParticle(*Solver, {50.f, 0.f, 0.f}, 1.f, 0.1f));
    ASSERT_TRUE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    EXPECT_EQ(Solver->ReadPositions()[ball], glm::vec3(0.f, 0.f, 0.f));
    EXPECT_EQ(Solver->ReadPositions()[point], glm::vec3(0.05f, 0.f, 0.f));
}

TEST_F(GpuParticleSolverTest, TheParticlesThatCanTouchEachOtherTouchThePlanesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    // What the planes do is in the shaders of the contacts between particles too: two spheres far from each other fall, bounce
    // on a floor that rises under them, and come to rest.
    SetSettings({.Restitution = 0.5f});
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        static_cast<void>(AddParticle(solver, {0.f, 0.4f, 0.f}, 1.f, 0.1f));
        static_cast<void>(AddParticle(solver, {5.f, 0.7f, 0.f}, 2.f, 0.05f));
    });
    ASSERT_TRUE(Solver->CanParticlesTouch());
    for (int frame{0}; frame < 90; ++frame) {
        if (frame >= 20 && frame < 30) {
            OnBoth([&](auto& solver) { solver.MovePlane(0, Plane{.Normal = {0.f, 1.f, 0.f}, .Distance = -0.01f * static_cast<float>(frame - 19)}); });
        }
        Simulate(Step);
        ASSERT_LT(LargestDifference(), 1e-4f) << "frame " << frame;
        ASSERT_LT(LargestVelocityDifference(), 1e-3f) << "frame " << frame;
    }
    EXPECT_NEAR(Solver->ReadPositions()[0].y, 0.2f, 1e-3f);
}

TEST_F(GpuParticleSolverTest, ParticlesFarApartDoNotPushEachOtherWhateverTheSlotsTheyShare) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    // Many more cells than the table has slots: several share each. A sphere among them falls and rests as one alone does.
    std::vector<glm::vec3> positions{};
    for (int x{0}; x < 40; ++x) {
        for (int z{0}; z < 40; ++z) {
            positions.emplace_back(static_cast<float>(x) * 0.7f, 0.5f, static_cast<float>(z) * 0.7f);
        }
    }
    const auto spheres{Solver->AddParticles(positions, std::vector<float>(positions.size(), 1.f), {.Radius = 0.1f, .WithEachOther = true})};
    Reference.SetPlanes(std::vector{Floor});
    const auto alone{AddParticle(Reference, positions[0], 1.f, 0.1f)};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
        Reference.Step(Step);
    }
    const auto where{Solver->ReadPositions()};
    for (auto i{0uz}; i < positions.size(); ++i) {
        EXPECT_VEC3_NEAR(where[spheres.First + i], positions[i] + (Reference.GetPositions()[alone] - positions[0]), 1e-4f) << "sphere " << i;
    }
}

TEST_F(GpuParticleSolverTest, ASphereThatFallsOnAClothThatLiesOnTheFloorRestsOnIt) {
    if (!HasOpenGL()) { return; }
    Solver->SetPlanes(std::vector{Floor});
    const auto cloth{AddCloth(*Solver, {0.f, 0.02f, 0.f}, 11, false, 0.02f)};
    // Over the particle in the middle of the cloth.
    const auto ball{AddParticle(*Solver, {0.5f, 0.5f, 0.5f}, 0.05f, 0.1f)};
    for (int frame{0}; frame < 120; ++frame) {
        Solver->Step(Step);
    }
    // On the cloth, which is 4 cm thick, and not on the floor through it.
    EXPECT_NEAR(Solver->ReadPositions()[ball].y, 0.14f, 5e-3f);
    EXPECT_NEAR(Solver->ReadPositions()[cloth.First + 60].y, 0.02f, 2e-3f);
}

TEST_F(GpuParticleSolverTest, TheContactsAreLookedForOnlyWhenTwoParticlesCanTouch) {
    if (!HasOpenGL()) { return; }
    // An object alone, or what does not collide: the substeps end with the planes alone.
    static_cast<void>(AddCloth(*Solver, glm::vec3{0.f}, 5, true, 0.02f));
    static_cast<void>(AddRope(*Solver, {0.f, 3.f, 0.f}, 4));
    const auto colors{Solver->GetConstraintColorCount()};
    EXPECT_FALSE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * (colors + 2u));

    // A sphere, which collides with the cloth. In each substep the grid, the contacts, and their velocities; and twice in the
    // step, which particles of the two objects have something to touch.
    const auto ball{AddParticle(*Solver, {5.f, 0.f, 0.f}, 1.f, 0.1f)};
    EXPECT_TRUE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * (colors + 4u) + 2u);

    Solver->RemoveParticles({ball, 1});
    EXPECT_FALSE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * (colors + 2u));

    // Two spheres that collide with everything, and then none.
    const auto spheres{AddBlock(*Solver, {9.f, 0.f, 0.f}, {2, 1, 1})};
    EXPECT_TRUE(Solver->CanParticlesTouch());
    Solver->RemoveParticles(spheres);
    EXPECT_FALSE(Solver->CanParticlesTouch());
}

TEST_F(GpuParticleSolverTest, ParticlesThatCollideWithEverythingAreAllLookedFor) {
    if (!HasOpenGL()) { return; }
    const auto block{AddBlock(*Solver, {0.f, 5.f, 0.f}, {3, 3, 3})};
    Solver->Step(Step);
    EXPECT_EQ(Solver->ReadSearchedParticleCount(), block.Count);
    // No objects to tell apart: the substeps alone.
    EXPECT_EQ(Solver->GetDispatchCount(), 10u * 4u);
}

TEST_F(GpuParticleSolverTest, OnlyTheParticlesOfAnObjectThatAreNearSomethingElseAreLookedFor) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    // Two cloths of 3 m, 10 m apart: they could touch, and none of their particles has anything to.
    const auto cloth{AddCloth(*Solver, {0.f, 1.f, 0.f}, 31, false, 0.02f)};
    static_cast<void>(AddCloth(*Solver, {10.f, 1.f, 0.f}, 31, false, 0.02f));
    ASSERT_TRUE(Solver->CanParticlesTouch());
    Solver->Step(Step);
    EXPECT_EQ(Solver->ReadSearchedParticleCount(), 0u);

    // A sphere over a corner of the first: the sphere, and the particles of that cloth that are around it.
    const auto ball{AddParticle(*Solver, {0.f, 1.3f, 0.f}, 1.f, 0.1f)};
    Solver->Step(Step);
    const auto searched{Solver->ReadSearchedParticleCount()};
    EXPECT_GT(searched, 10u);
    EXPECT_LT(searched, cloth.Count / 2);

    // Gone: nothing again.
    Solver->RemoveParticles({ball, 1});
    Solver->Step(Step);
    EXPECT_EQ(Solver->ReadSearchedParticleCount(), 0u);
}

TEST_F(GpuParticleSolverTest, WhatComesFastIsLookedForBeforeItArrives) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    const auto wall{AddParticle(*Solver, {0.f, 0.f, 0.f}, 0.f, 0.1f)};
    // Places for many particles, so that the table has many slots: with few, the regions of the two would share one anyway.
    static_cast<void>(Solver->AddParticles(std::vector<glm::vec3>(4000, glm::vec3{500.f}), std::vector<float>(4000, 0.f)));
    // A meter in a step: when the step in which it arrives begins it is 1.15 m from the wall, in another region (they are a
    // meter large, from 0), which the wall does not reach either. It is looked for in the ones it is going to.
    const auto bullet{AddParticle(*Solver, {-2.15f, 0.f, 0.f}, 1.f, 0.1f)};
    Solver->SetVelocity(bullet, {60.f, 0.f, 0.f});
    Solver->Step(Step);
    ASSERT_NEAR(Solver->ReadPositions()[bullet].x, -1.15f, 1e-4f);
    ASSERT_EQ(Solver->ReadSearchedParticleCount(), 0u) << "not yet";
    for (int frame{0}; frame < 10; ++frame) {
        Solver->Step(Step);
        ASSERT_LT(Solver->ReadPositions()[bullet].x, -0.2f + 1e-3f) << "frame " << frame;
    }
    EXPECT_EQ(Solver->ReadPositions()[wall], glm::vec3{0.f});
}

TEST_F(GpuParticleSolverTest, WhatStartsToFallIsLookedForWhereTheGravityTakesIt) {
    if (!HasOpenGL()) { return; }
    // A sphere at rest half a millimeter over a region (they are a meter large, from 0), and a fixed one just under it, in that
    // region: in a step the gravity takes the first 1.5 mm down, 0.8 into the other.
    const auto under{AddParticle(*Solver, {0.f, 0.8998f, 0.f}, 0.f, 0.1f)};
    const auto falling{AddParticle(*Solver, {0.f, 1.1005f, 0.f}, 1.f, 0.1f)};
    // Places for many particles, so that the table has many slots: with few, the regions of the two would share one anyway.
    static_cast<void>(Solver->AddParticles(std::vector<glm::vec3>(4000, glm::vec3{500.f}), std::vector<float>(4000, 0.f)));
    Solver->Step(Step);
    EXPECT_GE(Distance(under, falling), 0.2f - 1e-5f);
}

TEST_F(GpuParticleSolverTest, WithAnOddNumberOfSubstepsThePositionsAreStillWhereTheyAreRead) {
    if (!HasOpenGL()) { return; }
    // The contacts write the positions in another buffer in every substep: after three, the one that was the other.
    SetSettings({.Substeps = 3});
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        static_cast<void>(AddParticle(solver, {0.f, 0.3f, 0.f}, 1.f, 0.1f));
        static_cast<void>(AddParticle(solver, {5.f, 0.5f, 0.f}, 1.f, 0.1f));
        static_cast<void>(AddRope(solver, {0.f, 3.f, 0.f}, 4));
    });
    ASSERT_TRUE(Solver->CanParticlesTouch());
    for (int frame{0}; frame < 5; ++frame) {
        const std::vector<glm::vec3> before{Solver->ReadPositions().begin(), Solver->ReadPositions().end()};
        Simulate(Step);
        ASSERT_LT(LargestDifference(), 1e-4f) << "frame " << frame;
        ASSERT_TRUE(std::ranges::equal(Solver->ReadPreviousPositions(), before)) << "frame " << frame;

        // What who draws the particles finds in the buffers.
        std::vector<glm::vec4> drawn(Solver->GetParticleCount());
        glGetNamedBufferSubData(Solver->GetPositionBuffer(), 0, static_cast<GLsizeiptr>(drawn.size() * sizeof(glm::vec4)), drawn.data());
        for (auto i{0uz}; i < drawn.size(); ++i) {
            ASSERT_EQ(glm::vec3{drawn[i]}, Solver->ReadPositions()[i]) << "frame " << frame << ", particle " << i;
        }
    }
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

TEST_F(GpuParticleSolverTest, TheParticlesOfAnObjectAreKeptApartByItsSelfDistanceAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    // 30 cm apart when the object is at rest, and coming together. Nothing else: an object alone can touch itself.
    OnBoth([](auto& solver) {
        const std::vector positions{glm::vec3{0.f}, glm::vec3{0.3f, 0.f, 0.f}};
        const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.2f})};
        solver.SetVelocity(object.First, {1.f, 0.f, 0.f});
        solver.SetVelocity(object.First + 1, {-1.f, 0.f, 0.f});
    });
    ASSERT_TRUE(Solver->CanParticlesTouch());
    for (int frame{0}; frame < 30; ++frame) {
        Simulate(Step);
        ASSERT_GE(Distance(0, 1), 0.2f - 1e-4f) << "frame " << frame;
    }
    EXPECT_NEAR(Distance(0, 1), 0.2f, 1e-3f) << "they met, and stopped";
    EXPECT_LT(LargestDifference(), 1e-4f);
    EXPECT_EQ(Solver->ReadSearchedParticleCount(), 2u);
}

TEST_F(GpuParticleSolverTest, TwoParticlesThatAreNextToEachOtherAtRestGoThroughEachOther) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    // 5 cm apart at rest, closer than the object is kept out of itself: what links them holds them, and here nothing does. And
    // a third one, 20 cm from the first, which is kept out.
    const std::vector positions{glm::vec3{3.f, 1.f, 2.f}, glm::vec3{3.05f, 1.f, 2.f}, glm::vec3{3.f, 1.2f, 2.f}};
    const auto object{Solver->AddParticles(positions, std::vector<float>{1.f, 1.f, 0.f}, {.SelfDistance = 0.1f})};
    Solver->SetVelocity(object.First, {1.f, 1.f, 0.f});
    for (int frame{0}; frame < 30; ++frame) {
        Solver->Step(Step);
        ASSERT_GE(Distance(object.First, object.First + 2), 0.1f - 1e-4f) << "frame " << frame;
    }
    EXPECT_GT(Solver->ReadPositions()[object.First].x, 3.4f) << "through the second one";
    EXPECT_EQ(Solver->ReadPositions()[object.First + 1], positions[1]);
}

TEST_F(GpuParticleSolverTest, ALayerOfAnObjectThatIsKeptOutOfItselfLiesOnAnotherOne) {
    if (!HasOpenGL()) { return; }
    for (const auto selfDistance : {0.1f, 0.f}) {
        SCOPED_TRACE(selfDistance);
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        const auto layers{AddTwoLayers(*Solver, 0.f, 0.5f, 4, {.SelfDistance = selfDistance})};
        EXPECT_EQ(Solver->CanParticlesTouch(), selfDistance > 0.f);
        for (int frame{0}; frame < 60; ++frame) {
            Solver->Step(Step);
        }
        for (uint32_t i{0}; i < 16; ++i) {
            const auto height{Solver->ReadPositions()[layers.First + 16 + i].y};
            if (selfDistance > 0.f) {
                // Each particle over the same one of the lower layer.
                ASSERT_NEAR(height, 0.1f, 5e-3f) << "particle " << i;
            } else {
                ASSERT_LT(height, -1.f) << "particle " << i << " goes through";
            }
        }
    }
}

TEST_F(GpuParticleSolverTest, AnObjectKeptOutOfItselfTouchesTheOthersAtItsRadius) {
    if (!HasOpenGL()) { return; }
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.3f, 0.f, 0.f}};
    const auto object{Solver->AddParticles(positions, std::vector<float>(2, 0.f), {.Radius = 0.02f, .SelfDistance = 0.2f})};
    const auto ball{AddParticle(*Solver, {0.f, 0.5f, 0.f}, 1.f, 0.1f)};
    // And one that is kept out of itself and collides with nothing else: the ball goes through it.
    const std::vector others{glm::vec3{0.f, -1.f, 0.f}, glm::vec3{0.3f, -1.f, 0.f}};
    static_cast<void>(Solver->AddParticles(others, std::vector<float>(2, 0.f), {.SelfDistance = 0.2f}));
    const auto falling{AddParticle(*Solver, {0.3f, 0.5f, 0.f}, 1.f, 0.1f)};
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_NEAR(Distance(object.First, ball), 0.12f, 1e-3f);
    EXPECT_NEAR(Distance(object.First + 1, falling), 0.12f, 1e-3f);
    Solver->RemoveParticles(object);
    for (int frame{0}; frame < 60; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_LT(Solver->ReadPositions()[ball].y, -2.f);
    EXPECT_LT(Solver->ReadPositions()[falling].y, -2.f);
}

TEST_F(GpuParticleSolverTest, AParticleOfAnObjectKeptOutOfItselfGoesNoFurtherThanAPartOfThatInASubstepAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    // Far from each other: nothing touches. One too fast, one slow enough, and one that is not kept out of anything; then they fall.
    OnBoth([](auto& solver) {
        const std::vector positions{glm::vec3{0.f}, glm::vec3{0.f, 50.f, 0.f}};
        const auto object{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.1f})};
        const auto free{solver.AddParticles(std::vector{glm::vec3{0.f, -50.f, 0.f}}, std::vector{1.f})};
        solver.SetVelocity(object.First, {60.f, 0.f, 80.f});
        solver.SetVelocity(object.First + 1, {3.f, 0.f, 4.f});
        solver.SetVelocity(free.First, {60.f, 0.f, 80.f});
    });
    Simulate(Step);
    const auto limit{VE::Particle::SelfTravelShare * 0.1f * 10.f};
    // The gravity of a step moves it by 1.5 mm.
    EXPECT_NEAR(glm::length(Solver->ReadPositions()[0]), limit, 2e-3f);
    EXPECT_GT(glm::distance(Solver->ReadPositions()[2], glm::vec3(0.f, -50.f, 0.f)), 1.6f) << "not kept out of anything";
    EXPECT_LT(LargestDifference(), 1e-4f);
    Simulate(3.f);
    EXPECT_NEAR(glm::length(Solver->ReadVelocities()[1]), limit / Step, 1e-2f) << "what falls stops getting faster";
    EXPECT_LT(Solver->ReadVelocities()[2].y, -25.f);
    EXPECT_LT(LargestDifference(), 1e-2f);
}

TEST_F(GpuParticleSolverTest, WhatIsKeptOutOfItselfLeavesWhatItIsInAsFastAsItMayGoAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    SetSettings({.Gravity = glm::vec3{0.f}});
    // A meter under a floor that is put on them, and one in a box: of an object that is kept out of itself, far from each other.
    // And one that is not, under the floor.
    OnBoth([](auto& solver) {
        const std::vector positions{glm::vec3{0.f, -1.f, 0.f}, glm::vec3{50.f, 1.f, 0.f}};
        static_cast<void>(solver.AddParticles(positions, std::vector<float>(2, 1.f), {.Radius = 0.02f, .SelfDistance = 0.1f}));
        static_cast<void>(solver.AddParticles(std::vector{glm::vec3{20.f, -1.f, 0.f}}, std::vector{1.f}, {.Radius = 0.02f, .WithEachOther = true}));
        solver.SetPlanes(std::vector{Floor});
        solver.SetSolids(std::vector{Solid{.Kind = SolidKind::Box, .Position = {50.f, 1.2f, 0.f}, .HalfSize = glm::vec3{1.f}}});
    });
    Simulate(Step);
    // 2 cm in each of the 10 substeps: a fifth of how far they are kept. The other one, all the way.
    EXPECT_NEAR(Solver->ReadPositions()[0].y, -0.8f, 1e-5f);
    EXPECT_NEAR(Solver->ReadPositions()[1].y, 0.8f, 1e-5f) << "out of the bottom of the box, which is the nearest side";
    EXPECT_NEAR(Solver->ReadPositions()[2].y, 0.02f, 1e-6f);
    EXPECT_LT(LargestDifference(), 1e-5f);
    Simulate(6.f * Step);
    EXPECT_NEAR(Solver->ReadPositions()[0].y, 0.02f, 1e-5f);
    EXPECT_LT(glm::length(Solver->ReadVelocities()[0]), 1e-3f) << "taken out, not thrown";
    EXPECT_LT(LargestDifference(), 1e-5f);
}

TEST_F(GpuParticleSolverTest, WhatTakesThePlaceOfAnObjectKeptOutOfItselfIsNot) {
    if (!HasOpenGL()) { return; }
    SetSettings(WithoutGravity);
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.3f, 0.f, 0.f}};
    const auto object{Solver->AddParticles(positions, std::vector<float>(2, 1.f), {.SelfDistance = 0.2f})};
    Solver->RemoveParticles(object);
    EXPECT_FALSE(Solver->CanParticlesTouch());
    const auto other{Solver->AddParticles(positions, std::vector<float>(2, 1.f))};
    ASSERT_EQ(other.First, object.First);
    // What makes the contacts be looked for.
    static_cast<void>(AddBlock(*Solver, {50.f, 0.f, 0.f}, {2, 1, 1}));
    Solver->SetVelocity(other.First, {1.f, 0.f, 0.f});
    for (int frame{0}; frame < 30; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_GT(Solver->ReadPositions()[other.First].x, Solver->ReadPositions()[other.First + 1].x) << "through the other one";
}

TEST_F(GpuParticleSolverTest, AClothThatIsKeptOutOfItselfDoesNotFallIntoItself) {
    if (!HasOpenGL()) { return; }
    // A cloth that hangs by two corners, half of it on the floor: it folds onto itself there. No two of its particles closer
    // than its threads are long, but the ones that a thread links.
    constexpr uint32_t side{11};
    std::vector<glm::vec3> positions{};
    OnBoth([&](auto& solver) {
        positions.clear();
        solver.SetPlanes(std::vector{Floor});
        // As AddCloth() makes it, but vertical: the first row at the top, held by its two ends.
        std::vector<float> inverseMasses{};
        for (uint32_t row{0}; row < side; ++row) {
            for (uint32_t column{0}; column < side; ++column) {
                positions.emplace_back(0.1f * static_cast<float>(column), 0.5f - 0.1f * static_cast<float>(row), 0.001f * static_cast<float>(row));
                inverseMasses.push_back(row == 0 && (column == 0 || column == side - 1) ? 0.f : 100.f);
            }
        }
        const auto cloth{solver.AddParticles(positions, inverseMasses, {.Radius = 0.02f, .SelfDistance = 0.1f})};
        std::vector<DistanceConstraint> constraints{};
        const auto link{[&](const uint32_t row, const uint32_t column, const uint32_t otherRow, const uint32_t otherColumn) {
            if (otherRow < side && otherColumn < side) {
                const auto first{row * side + column};
                const auto second{otherRow * side + otherColumn};
                constraints.push_back({.First = cloth.First + first, .Second = cloth.First + second, .RestLength = glm::distance(positions[first], positions[second])});
            }
        }};
        for (uint32_t row{0}; row < side; ++row) {
            for (uint32_t column{0}; column < side; ++column) {
                link(row, column, row, column + 1);
                link(row, column, row + 1, column);
                link(row, column, row + 1, column + 1);
                link(row, column + 1, row + 1, column);
            }
        }
        static_cast<void>(solver.AddDistanceConstraints(constraints));
    });
    // Of how far two particles are kept, how far the two that are the closest are.
    const auto closest{[&](const std::span<const glm::vec3> where) {
        auto least{1.f};
        for (uint32_t i{0}; i < side * side; ++i) {
            for (auto j{i + 1}; j < side * side; ++j) {
                if (glm::distance(positions[i], positions[j]) > 0.1f * VE::Particle::NextToEachOther) {
                    least = std::min(least, glm::distance(where[i], where[j]) / 0.1f);
                }
            }
        }
        return least;
    }};
    auto least{1.f};
    auto leastOnTheCpu{1.f};
    for (int frame{0}; frame < 180; ++frame) {
        Simulate(Step);
        least = std::min(least, closest(Solver->ReadPositions()));
        leastOnTheCpu = std::min(leastOnTheCpu, closest(Reference.GetPositions()));
    }
    // Measured: 0.65 at the least while it falls and 1.00 when it lies, and on the CPU 0.89 and 1.00. Softer than on the CPU
    // while it falls: all the particles are pushed at once there. (Before its particles were kept from going further than a
    // part of that distance in a substep: 0.56, and 0.63 or 0.80 when it lay; on the CPU 0.16 while it fell.)
    EXPECT_GT(least, 0.5f);
    EXPECT_GT(closest(Solver->ReadPositions()), 0.9f);
    EXPECT_GT(leastOnTheCpu, 0.8f);
    EXPECT_GT(closest(Reference.GetPositions()), 0.9f);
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

TEST_F(GpuParticleSolverTest, WhatSlidesOnThePlanesIsHeldByTheFrictionAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    for (const auto canTouch : {false, true}) {
        SCOPED_TRACE(canTouch ? "with the contacts between particles" : "with the planes alone");
        // A sphere on a plane, with a friction of 0.5, for a second and a half: where it is then, the same as on the CPU.
        const auto slide{[&](const Plane& plane, const glm::vec3 velocity) {
            Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
            Reference = ParticleSolver{};
            SetSettings({.Friction = 0.5f});
            OnBoth([&](auto& solver) {
                solver.SetPlanes(std::vector{plane});
                solver.SetVelocity(AddParticle(solver, plane.Normal * 0.1f, 1.f, 0.1f), velocity);
                if (canTouch) {
                    // What it could touch, far away.
                    static_cast<void>(AddParticle(solver, plane.Normal * 0.1f + glm::vec3{0.f, 0.f, 20.f}, 1.f, 0.1f));
                }
            });
            EXPECT_EQ(Solver->CanParticlesTouch(), canTouch);
            for (int frame{0}; frame < 90; ++frame) {
                Simulate(Step);
            }
            // The two round differently, and what slides for meters is further apart for it: measured, 0.2 mm after 5 m.
            EXPECT_LT(LargestDifference(), 1e-3f);
            return Solver->ReadPositions()[0] - plane.Normal * 0.1f;
        }};
        // On a floor it is slowed by the friction times the gravity: it goes v * v / (2 * friction * gravity) far.
        EXPECT_NEAR(glm::length(slide(Floor, {3.f, 0.f, 1.f})), 10.f / (2.f * 0.5f * Gravity), 0.03f);
        EXPECT_LT(glm::length(Solver->ReadVelocities()[0]), 1e-3f);
        // On a slope of 20 degrees, a tangent of 0.36, it stays. On one of 40, a tangent of 0.84, it slides.
        EXPECT_LT(glm::length(slide(Slope(20.f), glm::vec3{0.f})), 1e-4f);
        EXPECT_GT(glm::length(slide(Slope(40.f), glm::vec3{0.f})), 1.f);
    }
}

TEST_F(GpuParticleSolverTest, ASphereStaysOnAnotherOneWhenTheFrictionHoldsIt) {
    if (!HasOpenGL()) { return; }
    // On a fixed sphere of half a meter, 10 degrees from its top: a tangent of 0.18.
    const glm::vec3 start{0.6f * std::sin(glm::radians(10.f)), 0.6f * std::cos(glm::radians(10.f)), 0.f};
    for (const auto friction : {0.5f, 0.f}) {
        SCOPED_TRACE(friction);
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        Solver->SetSettings({.Friction = friction});
        static_cast<void>(AddParticle(*Solver, glm::vec3{0.f}, 0.f, 0.5f));
        const auto ball{AddParticle(*Solver, start, 1.f, 0.1f)};
        for (int frame{0}; frame < 180; ++frame) {
            Solver->Step(Step);
        }
        if (friction > 0.f) {
            EXPECT_LT(glm::distance(Solver->ReadPositions()[ball], start), 1e-3f);
        } else {
            EXPECT_LT(Solver->ReadPositions()[ball].y, -1.f) << "it slid off";
        }
    }
}

TEST_F(GpuParticleSolverTest, FrictionBetweenParticlesSlowsWhatSlidesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    // Two spheres that meet off their centers: each goes on along the other, less fast when they hold each other.
    auto speedAlong{0.f};
    for (const auto friction : {0.f, 0.8f}) {
        SCOPED_TRACE(friction);
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        Reference = ParticleSolver{};
        SetSettings({.Gravity = glm::vec3{0.f}, .Friction = friction});
        OnBoth([](auto& solver) {
            const auto left{AddParticle(solver, {-1.f, 0.f, 0.f}, 1.f, 0.2f)};
            const auto right{AddParticle(solver, {1.f, 0.3f, 0.f}, 2.f, 0.2f)};
            solver.SetVelocity(left, {3.f, 0.f, 0.f});
            solver.SetVelocity(right, {-1.f, 0.f, 0.f});
        });
        Simulate(1.f);
        const auto velocities{Solver->ReadVelocities()};
        EXPECT_VEC3_NEAR(velocities[0] * 1.f + velocities[1] * 2.f, glm::vec3(1.f, 0.f, 0.f), 1e-4f);
        EXPECT_LT(LargestVelocityDifference(), 2e-3f);
        const auto apart{velocities[0].x - velocities[1].x};
        if (friction == 0.f) {
            speedAlong = apart;
        } else {
            EXPECT_LT(apart, speedAlong - 0.2f);
        }
    }
}

TEST_F(GpuParticleSolverTest, SpheresMakeAHeapWithFrictionAndALayerWithout) {
    if (!HasOpenGL()) { return; }
    for (const auto friction : {0.5f, 0.f}) {
        SCOPED_TRACE(friction);
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        Solver->SetSettings({.Friction = friction});
        Solver->SetPlanes(std::vector{Floor});
        const auto block{AddUnevenBlock(*Solver, {4, 6, 4})};
        // What holds never pushes: the energy is never more than it was when they were let go.
        const auto energy{[&] {
            const auto velocities{Solver->ReadVelocities()};
            const auto where{Solver->ReadPositions()};
            auto total{0.f};
            for (auto i{block.First}; i < block.First + block.Count; ++i) {
                total += 0.5f * glm::dot(velocities[i], velocities[i]) + Gravity * where[i].y;
            }
            return total;
        }};
        const auto start{energy()};
        for (int frame{0}; frame < 360; ++frame) {
            Solver->Step(Step);
            ASSERT_LE(energy(), start * 1.001f) << "frame " << frame;
        }
        auto highest{0.f};
        for (const auto position : Solver->ReadPositions().subspan(block.First, block.Count)) {
            highest = std::max(highest, position.y);
        }
        // Measured: 0.65 m with friction, of the 1.25 they are let go from (1.01 on the CPU, where a pile is stiffer), and all on
        // the floor without.
        if (friction > 0.f) {
            EXPECT_GT(highest, 0.35f) << "some lie on the others";
        } else {
            EXPECT_LT(highest, 0.25f) << "they went apart";
        }
    }
}

TEST_F(GpuParticleSolverTest, ASphereThatSlidesIntoACornerIsHeldByBothPlanesAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    // A floor and a wall that leans over it, with friction and a bounce: the sphere slides on the first into the second, and each
    // holds what slides along it. With the contacts between particles too, which find the planes again to set the speeds.
    for (const auto canTouch : {false, true}) {
        SCOPED_TRACE(canTouch ? "with the contacts between particles" : "with the planes alone");
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        Reference = ParticleSolver{};
        SetSettings({.Restitution = 0.5f, .Friction = 0.4f});
        OnBoth([&](auto& solver) {
            solver.SetPlanes(std::vector{Floor, Plane{.Normal = glm::normalize(glm::vec3{-1.f, -0.3f, 0.2f}), .Distance = 1.f}});
            solver.SetVelocity(AddParticle(solver, {0.f, 0.3f, 0.f}, 1.f, 0.1f), {4.f, 0.f, 1.f});
            if (canTouch) {
                static_cast<void>(AddParticle(solver, {0.f, 0.1f, 20.f}, 1.f, 0.1f));
            }
        });
        ASSERT_EQ(Solver->CanParticlesTouch(), canTouch);
        auto largest{0.f};
        for (int frame{0}; frame < 90; ++frame) {
            Simulate(Step);
            largest = std::max(largest, LargestDifference());
            ASSERT_LT(LargestVelocityDifference(), 5e-3f) << "frame " << frame;
        }
        // Measured: 0.3 mm at the most, of a sphere that slides for a meter and bounces: the two round differently.
        EXPECT_LT(largest, 5e-4f);
        EXPECT_LT(glm::length(Solver->ReadVelocities()[0]), 1e-2f) << "at rest in the corner";
    }
}

TEST_F(GpuParticleSolverTest, FrictionTakesNothingFromWhatAContactDoesAlongItsNormalAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    // A ball that falls on a floor going sideways, and bounces: as on the CPU, where it bounces as high as without friction.
    SetSettings({.Restitution = 0.8f, .Friction = 0.5f});
    OnBoth([](auto& solver) {
        solver.SetPlanes(std::vector{Floor});
        solver.SetVelocity(AddParticle(solver, {0.f, 1.1f, 0.f}, 1.f, 0.1f), {2.f, 0.f, 0.f});
    });
    for (int frame{0}; frame < 60; ++frame) {
        Simulate(Step);
        ASSERT_LT(LargestDifference(), 1e-4f) << "frame " << frame;
        ASSERT_LT(LargestVelocityDifference(), 2e-3f) << "frame " << frame;
    }
    EXPECT_GT(Solver->ReadPositions()[0].y, 0.4f) << "it bounced";
}

// ---------------------------------------------------------------------------------------------------------------------
// The solids
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A sphere of half a meter at the origin.
constexpr Solid Rock{.Kind = SolidKind::Sphere, .Position = glm::vec3{0.f}, .HalfSize = glm::vec3{0.5f}};

// A box 2 m wide and deep and 1 m high, with its top at height 0.
constexpr Solid Table{.Kind = SolidKind::Box, .Position = {0.f, -0.5f, 0.f}, .HalfSize = {1.f, 0.5f, 1.f}};

}

// What the particles do with the solids is the same on the two solvers, with the planes alone and with the contacts between
// particles, which find the solids again to set the speeds.
class GpuSolids : public GpuParticleSolverTest, public testing::WithParamInterface<bool> {
protected:
    // Makes the two solvers again, and when the contacts between particles are wanted adds what makes them be looked for: another
    // sphere, far away.
    void Begin(const ParticleSolverSettings settings) {
        Solver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        Reference = ParticleSolver{};
        SetSettings(settings);
        if (GetParam()) {
            OnBoth([](auto& solver) { static_cast<void>(AddParticle(solver, {0.f, 300.f, 0.f}, 0.f, 0.1f)); });
        }
        First = GetParam() ? 1 : 0;
    }

    // The first particle added after Begin().
    uint32_t First{};
};

INSTANTIATE_TEST_SUITE_P(Contacts, GpuSolids, testing::Bool(), [](const auto& info) { return info.param ? "BetweenParticlesToo" : "WithTheSolidsAlone"; });

TEST_P(GpuSolids, ASphereRestsOnASolid) {
    if (!HasOpenGL()) { return; }
    Begin({});
    auto rock{Rock};
    rock.Position = {5.f, 0.f, 0.f};
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{Table, rock});
        // On the table, and on the top of the rock, where it does not slide off. One object: they do not touch each other.
        const std::vector positions{glm::vec3{0.3f, 1.f, -0.4f}, glm::vec3{5.f, 1.5f, 0.f}};
        static_cast<void>(solver.AddParticles(positions, std::vector<float>(2, 1.f), {.Radius = 0.1f}));
    });
    ASSERT_EQ(Solver->CanParticlesTouch(), GetParam());
    Simulate(2.f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First], glm::vec3(0.3f, 0.1f, -0.4f), 1e-4f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First + 1], glm::vec3(5.f, 0.6f, 0.f), 1e-4f);
    EXPECT_LT(glm::length(Solver->ReadVelocities()[First]), 1e-3f) << "at rest, not jittering";
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_P(GpuSolids, ASphereRestsOnACapsuleAndIsTakenOutOfIt) {
    if (!HasOpenGL()) { return; }
    Begin({});
    // Half a meter thick around an axis of 2 m along X, which a quarter of a turn around Z makes of its Y.
    const Solid lying{.Kind = SolidKind::Capsule,
                      .Position = glm::vec3{0.f},
                      .Rotation = glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f}),
                      .HalfSize = {0.5f, 1.f, 0.f}};
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{lying});
        // Over its middle, over the end of its axis, in it near its top, and beyond its round end. One object: they do not touch
        // each other.
        const std::vector positions{glm::vec3{0.6f, 1.5f, 0.f}, glm::vec3{-1.f, 1.5f, 0.f}, glm::vec3{0.2f, 0.3f, 0.f}, glm::vec3{1.8f, 1.5f, 0.f}};
        static_cast<void>(solver.AddParticles(positions, std::vector<float>(4, 1.f), {.Radius = 0.1f}));
    });
    Simulate(2.f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First], glm::vec3(0.6f, 0.6f, 0.f), 1e-4f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First + 1], glm::vec3(-1.f, 0.6f, 0.f), 1e-4f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First + 2], glm::vec3(0.2f, 0.6f, 0.f), 1e-4f) << "out of its top";
    EXPECT_LT(Solver->ReadPositions()[First + 3].y, -5.f) << "past it";
    EXPECT_LT(LargestDifference(), 1e-4f);
}

namespace {

// A square of 2 m in the plane of X and Z, around the origin: the two triangles of a mesh.
TriangleBvh MakeSquareMesh() {
    const std::vector vertices{glm::vec3{-1.f, 0.f, -1.f}, glm::vec3{1.f, 0.f, -1.f}, glm::vec3{1.f, 0.f, 1.f}, glm::vec3{-1.f, 0.f, 1.f}};
    const std::vector<uint32_t> indices{0, 2, 1, 0, 3, 2};
    return TriangleBvh{vertices, indices};
}

// A sheet of 10 by 10 squares of half a meter with low hills, from the origin: 200 triangles, a tree several levels deep.
TriangleBvh MakeHillsMesh() {
    constexpr uint32_t side{10};
    std::vector<glm::vec3> vertices{};
    std::vector<uint32_t> indices{};
    for (uint32_t z{0}; z <= side; ++z) {
        for (uint32_t x{0}; x <= side; ++x) {
            vertices.emplace_back(0.5f * static_cast<float>(x), 0.15f * (std::sin(static_cast<float>(x) * 0.9f) + std::cos(static_cast<float>(z) * 0.7f)),
                                  0.5f * static_cast<float>(z));
        }
    }
    for (uint32_t z{0}; z < side; ++z) {
        for (uint32_t x{0}; x < side; ++x) {
            const auto corner{z * (side + 1) + x};
            indices.insert(indices.end(), {corner, corner + side + 1, corner + 1, corner + 1, corner + side + 1, corner + side + 2});
        }
    }
    return TriangleBvh{vertices, indices};
}

}

TEST_P(GpuSolids, ASphereRestsOnAMeshAndFallsPastItsEdge) {
    if (!HasOpenGL()) { return; }
    Begin({});
    const auto square{MakeSquareMesh()};
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{Solid{.Kind = SolidKind::Mesh, .Position = {0.f, 1.f, 0.f}, .HalfSize = glm::vec3{1.f}, .Shape = &square}});
        const std::vector positions{glm::vec3{0.3f, 2.f, -0.4f}, glm::vec3{1.5f, 2.f, 0.f}};
        static_cast<void>(solver.AddParticles(positions, std::vector<float>(2, 1.f), {.Radius = 0.1f}));
    });
    Simulate(3.f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First], glm::vec3(0.3f, 1.1f, -0.4f), 1e-4f);
    EXPECT_LT(glm::length(Solver->ReadVelocities()[First]), 1e-3f) << "at rest, not jittering";
    EXPECT_LT(Solver->ReadPositions()[First + 1].y, -5.f) << "past its edge";
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_P(GpuSolids, AMeshHasTwoSidesAndWhatGoesThroughATriangleIsTakenBack) {
    if (!HasOpenGL()) { return; }
    Begin(WithoutGravity);
    const auto square{MakeSquareMesh()};
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{Solid{.Kind = SolidKind::Mesh, .Position = glm::vec3{0.f}, .HalfSize = glm::vec3{1.f}, .Shape = &square}});
        // From above and from below at 3 m/s, and one of 2 cm at 60 m/s: 10 cm in a substep, from one side to beyond the other.
        const std::vector positions{glm::vec3{0.2f, 1.f, 0.f}, glm::vec3{-0.2f, -1.f, 0.f}};
        const auto slow{solver.AddParticles(positions, std::vector<float>(2, 1.f), {.Radius = 0.1f})};
        solver.SetVelocity(slow.First, {0.f, -3.f, 0.f});
        solver.SetVelocity(slow.First + 1, {0.f, 3.f, 0.f});
        const auto fast{solver.AddParticles(std::vector{glm::vec3{0.6f, 0.5f, 0.5f}}, std::vector{1.f}, {.Radius = 0.01f})};
        solver.SetVelocity(fast.First, {0.f, -60.f, 0.f});
    });
    for (int frame{0}; frame < 60; ++frame) {
        Simulate(Step);
        ASSERT_GT(Solver->ReadPositions()[First + 2].y, 0.f) << "frame " << frame;
    }
    EXPECT_NEAR(Solver->ReadPositions()[First].y, 0.1f, 1e-4f);
    EXPECT_NEAR(Solver->ReadPositions()[First + 1].y, -0.1f, 1e-4f);
    EXPECT_NEAR(Solver->ReadPositions()[First + 2].y, 0.01f, 1e-4f);
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_P(GpuSolids, MeshesAreWhereTheirSolidsAreAsLargeAsTheySayAndCarryWhatLiesOnThem) {
    if (!HasOpenGL()) { return; }
    Begin({.Friction = 0.5f});
    const auto square{MakeSquareMesh()};
    const auto hills{MakeHillsMesh()};
    // The square twice as large, tilted and away; the same square as a lift; and the hills, far from both.
    const auto tilt{glm::angleAxis(glm::radians(20.f), glm::vec3{0.f, 0.f, 1.f})};
    const Solid slope{.Kind = SolidKind::Mesh, .Position = {10.f, 0.f, 0.f}, .Rotation = tilt, .HalfSize = glm::vec3{2.f}, .Shape = &square};
    Solid lift{.Kind = SolidKind::Mesh, .Position = glm::vec3{0.f}, .HalfSize = glm::vec3{1.f}, .Shape = &square};
    const Solid ground{.Kind = SolidKind::Mesh, .Position = {-20.f, 0.f, 0.f}, .HalfSize = glm::vec3{1.f}, .Shape = &hills};
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{slope, lift, ground});
        std::vector positions{glm::vec3{10.f, 0.f, 0.f} + tilt * glm::vec3{1.5f, 0.3f, 0.f}, glm::vec3{0.f, 0.1f, 0.f}};
        // And a ball over each square of the hills.
        for (int x{0}; x < 10; ++x) {
            for (int z{0}; z < 10; ++z) {
                positions.emplace_back(-20.f + 0.25f + 0.5f * static_cast<float>(x), 1.f, 0.25f + 0.5f * static_cast<float>(z));
            }
        }
        static_cast<void>(solver.AddParticles(positions, std::vector<float>(positions.size(), 1.f), {.Radius = 0.1f}));
    });
    for (int frame{1}; frame <= 45; ++frame) {
        lift.Position = glm::vec3{1.f, 1.f, 0.f} * (Step * static_cast<float>(frame));
        OnBoth([&](auto& solver) {
            solver.MoveSolid(1, lift);
            solver.Step(Step);
        });
    }
    const auto positions{Solver->ReadPositions()};
    // On the slope, a radius from its plane; on the lift, where it went.
    EXPECT_NEAR((glm::conjugate(tilt) * (positions[First] - glm::vec3{10.f, 0.f, 0.f})).y, 0.1f, 1e-3f);
    EXPECT_NEAR(positions[First + 1].y, 0.85f, 5e-3f);
    EXPECT_NEAR(positions[First + 1].x, 0.75f, 0.05f) << "held by the friction";
    // On the hills, none under them: each a radius from the surface, or more.
    for (uint32_t i{0}; i < 100; ++i) {
        const auto ball{positions[First + 2 + i] + glm::vec3{20.f, 0.f, 0.f}};
        const auto nearest{hills.FindClosest(ball, 10.f)};
        ASSERT_TRUE(nearest);
        ASSERT_GT(nearest->Distance, 0.1f - 2e-3f) << "ball " << i;
        ASSERT_GT(ball.y, nearest->Point.y) << "ball " << i << " is over them";
    }
    // Rolling down the hills, what the two round differently grows.
    EXPECT_LT(LargestDifference(), 2e-3f);
}

TEST_P(GpuSolids, ASphereBouncesAndSlidesOnASolidAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    Begin({.Restitution = 0.5f, .Friction = 0.3f});
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{Table});
        solver.SetVelocity(AddParticle(solver, {0.f, 1.f, 0.f}, 1.f, 0.1f), {0.5f, 0.f, 0.2f});
    });
    for (int frame{0}; frame < 90; ++frame) {
        Simulate(Step);
        ASSERT_LT(LargestDifference(), 1e-4f) << "frame " << frame;
        ASSERT_LT(LargestVelocityDifference(), 2e-3f) << "frame " << frame;
    }
    EXPECT_NEAR(Solver->ReadPositions()[First].y, 0.1f, 0.05f);
}

TEST_P(GpuSolids, ASphereSlidesOffASolidSphereUnlessTheFrictionHoldsIt) {
    if (!HasOpenGL()) { return; }
    // 10 degrees from the top of the rock: a tangent of 0.18.
    const glm::vec3 start{0.6f * std::sin(glm::radians(10.f)), 0.6f * std::cos(glm::radians(10.f)), 0.f};
    for (const auto friction : {0.5f, 0.f}) {
        SCOPED_TRACE(friction);
        Begin({.Friction = friction});
        OnBoth([&](auto& solver) {
            solver.SetSolids(std::vector{Rock});
            static_cast<void>(AddParticle(solver, start, 1.f, 0.1f));
        });
        for (int frame{0}; frame < 60; ++frame) {
            Simulate(Step);
            ASSERT_GE(glm::length(Solver->ReadPositions()[First]), 0.6f - 1e-4f) << "frame " << frame << ": in the rock";
        }
        // It rolls off faster and faster: what the two round differently grows with it.
        EXPECT_LT(LargestDifference(), 1e-3f);
        if (friction > 0.f) {
            EXPECT_LT(glm::distance(Solver->ReadPositions()[First], start), 1e-3f);
        } else {
            EXPECT_LT(Solver->ReadPositions()[First].y, 0.3f) << "it is sliding off";
        }
    }
}

TEST_P(GpuSolids, WhatIsInsideASolidIsTakenOutOfTheNearestSideWithoutBeingThrown) {
    if (!HasOpenGL()) { return; }
    Begin({.Gravity = glm::vec3{0.f}});
    auto rock{Rock};
    rock.Position = {20.f, 0.f, 0.f};
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{Table, rock});
        // 5 cm under the top, 10 cm from a side, and in the rock, 20 cm over its center.
        const std::vector positions{glm::vec3{0.2f, -0.05f, 0.3f}, glm::vec3{-0.9f, -0.5f, 0.f}, glm::vec3{20.f, 0.2f, 0.f}};
        static_cast<void>(solver.AddParticles(positions, std::vector<float>(3, 1.f), {.Radius = 0.1f}));
    });
    auto fastest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        Simulate(Step);
        const auto velocities{Solver->ReadVelocities()};
        for (auto particle{First}; particle < First + 3; ++particle) {
            fastest = std::max(fastest, glm::length(velocities[particle]));
        }
    }
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First], glm::vec3(0.2f, 0.1f, 0.3f), 0.02f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First + 1], glm::vec3(-1.1f, -0.5f, 0.f), 0.02f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[First + 2], glm::vec3(20.f, 0.6f, 0.f), 0.02f);
    EXPECT_LT(fastest, 0.5f);
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_P(GpuSolids, ASolidThatMovesCarriesWhatLiesOnItAsOnTheCpu) {
    if (!HasOpenGL()) { return; }
    Begin({.Friction = 0.5f});
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{Table});
        static_cast<void>(AddParticle(solver, {0.5f, 0.1f, 0.f}, 1.f, 0.1f));
    });
    Simulate(0.2f);
    // Up at 3 m/s, sideways at 1 m/s and turning around the vertical, for half a second: then it stops.
    auto table{Table};
    for (int frame{1}; frame <= 60; ++frame) {
        if (frame <= 30) {
            table.Position += glm::vec3{1.f, 3.f, 0.f} * Step;
            table.Rotation = glm::angleAxis(glm::radians(static_cast<float>(frame)), glm::vec3{0.f, 1.f, 0.f});
            OnBoth([&](auto& solver) { solver.MoveSolid(0, table); });
        }
        Simulate(Step);
        ASSERT_LT(LargestDifference(), 2e-4f) << "frame " << frame;
        if (frame == 30) {
            EXPECT_NEAR(Solver->ReadVelocities()[First].y, 3.f, 0.05f) << "it has the speed of what carries it";
            EXPECT_NEAR(Solver->ReadPositions()[First].y, table.Position.y + 0.6f, 2e-3f);
            EXPECT_GT(Solver->ReadPositions()[First].x, 0.6f) << "carried sideways";
            EXPECT_LT(Solver->ReadPositions()[First].z, -0.05f) << "and around";
        }
    }
    EXPECT_GT(Solver->ReadPositions()[First].y, table.Position.y + 0.6f + 0.2f) << "thrown when the table stops";
    EXPECT_EQ(Solver->GetSolids()[0].Position, table.Position);
}

TEST_P(GpuSolids, WhatLiesOnABoxThatLeansSlidesDownItsFace) {
    if (!HasOpenGL()) { return; }
    // 30 degrees around Z, without friction: along the face, at half the gravity.
    Begin({});
    auto ramp{Table};
    ramp.Rotation = glm::angleAxis(glm::radians(-30.f), glm::vec3{0.f, 0.f, 1.f});
    const auto up{ramp.Rotation * glm::vec3{0.f, 1.f, 0.f}};
    const auto start{ramp.Position + up * 0.6f};
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{ramp});
        static_cast<void>(AddParticle(solver, start, 1.f, 0.1f));
    });
    Simulate(0.5f);
    const auto moved{Solver->ReadPositions()[First] - start};
    EXPECT_NEAR(glm::dot(moved, up), 0.f, 1e-4f) << "on the face";
    EXPECT_NEAR(glm::length(moved), 0.5f * 0.5f * Gravity * 0.25f, 0.01f);
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_F(GpuParticleSolverTest, TranslatingMovesTheSolidsWithTheParticles) {
    if (!HasOpenGL()) { return; }
    OnBoth([&](auto& solver) {
        solver.SetSolids(std::vector{Table});
        static_cast<void>(AddParticle(solver, {0.f, 0.1f, 0.f}, 1.f, 0.1f));
    });
    Simulate(0.5f);
    OnBoth([](auto& solver) { solver.Translate({3.f, -40.f, 2.f}); });
    EXPECT_EQ(Solver->GetSolids()[0].Position, glm::vec3(3.f, -40.5f, 2.f));
    Simulate(0.5f);
    EXPECT_VEC3_NEAR(Solver->ReadPositions()[0], glm::vec3(3.f, -39.9f, 2.f), 1e-3f);
    EXPECT_LT(LargestDifference(), 1e-4f);
}

TEST_F(GpuParticleSolverTest, ASolidThatMovesWhileThereAreNoParticlesIsThereForTheOnesThatCome) {
    if (!HasOpenGL()) { return; }
    Solver->SetSolids(std::vector{Table});
    auto table{Table};
    table.Position.y = 2.f;
    Solver->MoveSolid(0, table);
    Solver->Step(Step);
    EXPECT_EQ(Solver->GetSolids()[0].Position, table.Position);
    // On it, where it is, and not thrown by it on its way there.
    const auto ball{AddParticle(*Solver, {0.f, 2.6f, 0.f}, 1.f, 0.1f)};
    for (int frame{0}; frame < 30; ++frame) {
        Solver->Step(Step);
    }
    EXPECT_NEAR(Solver->ReadPositions()[ball].y, 2.6f, 1e-3f);
}

TEST_F(GpuParticleSolverTest, AClothThatFallsOnASolidLiesOnIt) {
    if (!HasOpenGL()) { return; }
    // Over a rock of half a meter, on a floor: no particle of the cloth in the rock, and the middle of it on its top.
    Solver->SetSettings({.Friction = 0.5f});
    Solver->SetPlanes(std::vector{Plane{.Normal = {0.f, 1.f, 0.f}, .Distance = 0.5f}});
    Solver->SetSolids(std::vector{Rock});
    const auto cloth{AddCloth(*Solver, {-1.f, 0.8f, -1.f}, 21, false, 0.02f)};
    for (int frame{0}; frame < 180; ++frame) {
        Solver->Step(Step);
        const auto particles{Solver->ReadPositions().subspan(cloth.First, cloth.Count)};
        for (auto i{0uz}; i < particles.size(); ++i) {
            ASSERT_GE(glm::length(particles[i]), 0.52f - 1e-3f) << "frame " << frame << ", particle " << i;
            ASSERT_GE(particles[i].y, -0.48f - 1e-3f) << "frame " << frame << ", particle " << i;
        }
    }
    const auto particles{Solver->ReadPositions().subspan(cloth.First, cloth.Count)};
    EXPECT_NEAR(particles[10 * 21 + 10].y, 0.52f, 0.01f) << "the middle, on the top";
    EXPECT_LT(particles[0].y, 0.f) << "a corner, hanging down";
}

