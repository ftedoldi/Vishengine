// The physics in the scene: the ropes are made, simulated in the fixed steps, drawn between two steps, and freed with their entities.

#include "Support/GlmTesting.h"

#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/ParticleBody.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Debug/Systems/PhysicsDebugSystem.h"
#include "Resources/DrawnParticles.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/PhysicsState.h"
#include "Systems/PhysicsSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace {

constexpr float Step{1.f / 60.f};

class PhysicsSystemTest : public testing::Test {
protected:
    entt::entity MakeRope(const glm::vec3 position, const Rope& rope = {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.f}) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, Transform{position});
        PhysicsFactory::AddRope(Registry, entity, rope);
        return entity;
    }

    // A frame with these steps; returns the debug lines of the physics in it.
    const std::vector<DebugLines::Line>& Frame(const uint32_t steps = 1, const float alpha = 0.f) {
        Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = Step, .FixedSteps = steps, .FixedStepSeconds = Step, .FixedStepAlpha = alpha});
        Lines().clear();
        System.Update(Registry);
        PhysicsDebugSystem::Update(Registry);
        return Lines();
    }

    std::vector<DebugLines::Line>& Lines() { return Registry.ctx().get<DebugLines>().Lines; }

    // Where the last particle of the only rope is drawn.
    glm::vec3 RopeEnd() { return Lines().back().End; }

    entt::entity MakeFloor(const Transform& transform = Transform{}) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        PhysicsFactory::AddPlaneCollider(Registry, entity);
        return entity;
    }

    entt::entity MakeSphereCollider(const Transform& transform, const float radius = 0.5f) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        PhysicsFactory::AddSphereCollider(Registry, entity, {.Radius = radius});
        return entity;
    }

    entt::entity MakeBoxCollider(const Transform& transform, const glm::vec3 halfSize = glm::vec3{0.5f}) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        PhysicsFactory::AddBoxCollider(Registry, entity, {.HalfExtents = halfSize});
        return entity;
    }

    // A single sphere of 10 cm that collides, there.
    entt::entity MakeBall(const glm::vec3 position) { return MakeLooseParticles(position, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f}); }

    glm::vec3 VelocityOf(const entt::entity ball) { return System.GetSolver().GetVelocities()[Registry.get<ParticleBody>(ball).Particles.First]; }

    entt::entity MakeLooseParticles(const glm::vec3 position, const LooseParticles& particles = {.Counts = {3, 3, 3}, .Radius = 0.1f, .Mass = 0.1f}) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, Transform{position});
        PhysicsFactory::AddLooseParticles(Registry, entity, particles);
        return entity;
    }

    entt::entity MakeCloth(const Transform& transform, const Cloth& cloth) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        PhysicsFactory::AddCloth(Registry, entity, cloth);
        return entity;
    }

    // Where the particles of an entity are now (the origin of the solver is the one of the world).
    std::span<const glm::vec3> ParticlesOf(const entt::entity entity) {
        const auto [first, count]{Registry.get<ParticleBody>(entity).Particles};
        return System.GetSolver().GetPositions().subspan(first, count);
    }

    void Run(const int frames) {
        for (int i{0}; i < frames; ++i) {
            static_cast<void>(Frame(1));
        }
    }

    entt::registry Registry{};
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>()};
    DebugShowFlags& ShowFlags{Registry.ctx().emplace<DebugShowFlags>(DebugShowFlags{.PhysicsLines = true})};
    DebugLines& Debug{Registry.ctx().emplace<DebugLines>()};
    PhysicsState& State{Registry.ctx().emplace<PhysicsState>()};
    PhysicsColliders& Colliders{Registry.ctx().emplace<PhysicsColliders>()};
    PhysicsSystem System{Registry};
};

}

TEST_F(PhysicsSystemTest, ARopeIsMadeWhereItsEntityIs) {
    // Not yet updated by TransformSystem: the WorldTransform of the entity is still the default one.
    const auto rope{Registry.create()};
    TransformUtils::AddTransform(Registry, rope, Transform{{1.f, 2.f, 3.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f})});
    PhysicsFactory::AddRope(Registry, rope, {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.f});
    const auto& lines{Frame(0)};

    ASSERT_TRUE(Registry.all_of<ParticleBody>(rope));
    EXPECT_EQ(Registry.get<ParticleBody>(rope).Particles.Count, 5u);
    EXPECT_EQ(Registry.get<ParticleBody>(rope).Constraints.Count, 4u);
    ASSERT_EQ(lines.size(), 4u);
    EXPECT_VEC3_NEAR(lines.front().Start, glm::vec3(1.f, 2.f, 3.f), 1e-5f);
    // Along the X axis of the entity, turned towards -Z.
    EXPECT_VEC3_NEAR(lines.back().End, glm::vec3(1.f, 2.f, 1.f), 1e-5f);
}

TEST_F(PhysicsSystemTest, ARopeMovesOnlyInTheSteps) {
    MakeRope(glm::vec3{0.f});
    static_cast<void>(Frame(0));
    const auto start{RopeEnd()};
    for (int i{0}; i < 10; ++i) {
        static_cast<void>(Frame(0));
    }
    EXPECT_EQ(RopeEnd(), start) << "paused, or a frame shorter than a step";
    for (int i{0}; i < 30; ++i) {
        static_cast<void>(Frame(1));
    }
    EXPECT_LT(RopeEnd().y, start.y - 0.5f) << "it falls and swings";
}

TEST_F(PhysicsSystemTest, TheRopeHangsFromItsEntityWhereverItGoes) {
    const auto rope{MakeRope(glm::vec3{0.f})};
    static_cast<void>(Frame(1));
    // Dragged up by 5 m in a second; TransformSystem does not run meanwhile.
    for (int i{1}; i <= 60; ++i) {
        TransformUtils::SetRelativeTransform(Registry, rope, Transform{{0.f, 5.f * static_cast<float>(i) / 60.f, 0.f}});
        static_cast<void>(Frame(1, 1.f));
        EXPECT_VEC3_NEAR(Lines().front().Start, glm::vec3(0.f, 5.f * static_cast<float>(i) / 60.f, 0.f), 1e-5f) << "frame " << i;
    }
    for (int i{0}; i < 60; ++i) {
        static_cast<void>(Frame(1, 1.f));
    }
    EXPECT_NEAR(glm::distance(Lines().front().Start, Lines().front().End), 0.5f, 0.01f);
    EXPECT_LE(glm::distance(RopeEnd(), glm::vec3(0.f, 5.f, 0.f)), 2.01f) << "it hangs from there";
}

TEST_F(PhysicsSystemTest, WhatIsDrawnIsBetweenTheLastTwoSteps) {
    MakeRope(glm::vec3{0.f});
    for (int i{0}; i < 10; ++i) {
        static_cast<void>(Frame(1));
    }
    const auto& positions{System.GetSolver().GetPositions()};
    const std::vector<glm::vec3> before{positions.begin(), positions.end()};
    static_cast<void>(Frame(1, 0.25f));
    const auto last{Registry.get<ParticleBody>(*Registry.view<ParticleBody>().begin()).Particles};
    const auto end{last.First + last.Count - 1};
    EXPECT_VEC3_NEAR(RopeEnd(), glm::mix(before[end], positions[end], 0.25f), 1e-5f);
}

TEST_F(PhysicsSystemTest, ADestroyedRopeGivesItsParticlesToTheNextOne) {
    const auto first{MakeRope(glm::vec3{0.f})};
    static_cast<void>(Frame(1));
    const auto places{System.GetSolver().GetParticleCount()};
    const auto particles{Registry.get<ParticleBody>(first).Particles};
    Registry.destroy(first);

    const auto second{MakeRope({10.f, 0.f, 0.f})};
    const auto& lines{Frame(1)};
    EXPECT_EQ(Registry.get<ParticleBody>(second).Particles.First, particles.First);
    EXPECT_EQ(System.GetSolver().GetParticleCount(), places);
    ASSERT_EQ(lines.size(), 4u) << "only the lines of the new one";
    EXPECT_VEC3_NEAR(lines.front().Start, glm::vec3(10.f, 0.f, 0.f), 1e-5f);
}

TEST_F(PhysicsSystemTest, TheStepsDoNotWalkThePlacesOfADestroyedObject) {
    const auto particles{MakeLooseParticles({0.f, 5.f, 0.f}, {.Counts = {10, 10, 10}, .Radius = 0.1f, .Mass = 0.1f})};
    static_cast<void>(Frame(1));
    ASSERT_EQ(System.GetSolver().GetUsedParticleEnd(), 1000u);
    Registry.destroy(particles);

    // A rope in their place: the steps walk its five particles, not the thousand places that the others left.
    const auto rope{MakeRope({0.f, 5.f, 0.f})};
    static_cast<void>(Frame(1));
    EXPECT_EQ(Registry.get<ParticleBody>(rope).Particles.Count, 5u);
    EXPECT_EQ(System.GetSolver().GetUsedParticleEnd(), 5u);
}

TEST_F(PhysicsSystemTest, ARopeFarAwayIsPreciseAroundTheOriginOfTheSolver) {
    const auto endAfterASecond{[this](const glm::vec3 where) {
        const auto rope{MakeRope(where, {.Length = 2.f, .Segments = 8, .Mass = 1.f})};
        for (int i{0}; i < 60; ++i) {
            static_cast<void>(Frame(1));
        }
        const auto end{RopeEnd() - where};
        Registry.destroy(rope);
        return end;
    }};
    const auto nearby{endAfterASecond(glm::vec3{0.f})};
    Settings.Origin = {20000.f, 0.f, 0.f};
    EXPECT_VEC3_NEAR(endAfterASecond({20000.f, 0.f, 0.f}), nearby, 1e-3f);
}

TEST_F(PhysicsSystemTest, MovingTheOriginDoesNotMoveTheRopes) {
    MakeRope({5.f, 0.f, 0.f});
    for (int i{0}; i < 10; ++i) {
        static_cast<void>(Frame(1));
    }
    const auto end{RopeEnd()};
    Settings.Origin = {3.f, -1.f, 2.f};
    static_cast<void>(Frame(0));
    EXPECT_VEC3_NEAR(RopeEnd(), end, 1e-5f);
}

TEST_F(PhysicsSystemTest, TheLinesAreOnlyDrawnWhenAsked) {
    MakeRope(glm::vec3{0.f});
    ShowFlags.PhysicsLines = false;
    EXPECT_TRUE(Frame(1).empty());
}

TEST_F(PhysicsSystemTest, ARopeThatCannotBeMadeIsLeftAlone) {
    const auto rope{MakeRope(glm::vec3{0.f}, {.Segments = 0})};
    EXPECT_TRUE(Frame(1).empty());
    EXPECT_FALSE(Registry.all_of<ParticleBody>(rope));
}

TEST_F(PhysicsSystemTest, WorksWithoutItsResources) {
    entt::registry registry{};
    PhysicsSystem system{registry};
    const auto rope{registry.create()};
    PhysicsFactory::AddRope(registry, rope);
    EXPECT_NO_FATAL_FAILURE(system.Update(registry));
    EXPECT_TRUE(registry.all_of<ParticleBody>(rope));
}

// ---------------------------------------------------------------------------------------------------------------------
// The effects, which are not of this system, and what it publishes for them
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(PhysicsSystemTest, AnEffectIsNotSimulated) {
    const auto rope{MakeRope(glm::vec3{0.f})};
    const auto block{MakeLooseParticles({5.f, 0.f, 0.f})};
    Registry.emplace<PhysicsEffectTag>(rope);
    Run(2);
    // Nothing else simulates it here, as in an application without effects: it is not there.
    EXPECT_FALSE(Registry.all_of<ParticleBody>(rope));
    EXPECT_TRUE(Registry.all_of<ParticleBody>(block));
    EXPECT_EQ(System.GetSolver().GetUsedParticleEnd(), 27u);

    // What is simulated and becomes an effect goes, and what is no longer one comes.
    Registry.emplace<PhysicsEffectTag>(block);
    Registry.remove<PhysicsEffectTag>(rope);
    Run(1);
    EXPECT_TRUE(Registry.all_of<ParticleBody>(rope));
    EXPECT_FALSE(Registry.all_of<ParticleBody>(block));
    EXPECT_EQ(System.GetSolver().GetUsedParticleEnd(), 5u);
}

TEST_F(PhysicsSystemTest, TheCollidersArePublishedWhereTheyBeginAndWhereTheyGo) {
    const auto floor{MakeFloor(Transform{{0.f, -1.f, 0.f}})};
    const auto sphere{MakeSphereCollider(Transform{{1.f, 0.f, 0.f}})};
    Run(1);
    ASSERT_EQ(Colliders.Targets.Planes.size(), 1u);
    ASSERT_EQ(Colliders.Targets.Solids.size(), 1u);
    // They were not there before: they begin where they go.
    EXPECT_NEAR(Colliders.Starts.Planes[0].Distance, 1.f, 1e-6f);
    EXPECT_EQ(Colliders.Starts.Solids[0].Position, glm::vec3(1.f, 0.f, 0.f));

    TransformUtils::SetRelativeTransform(Registry, floor, Transform{{0.f, -2.f, 0.f}});
    TransformUtils::SetRelativeTransform(Registry, sphere, Transform{{2.f, 0.f, 0.f}});
    // In a frame without steps they do not get there.
    for (int frame{0}; frame < 2; ++frame) {
        static_cast<void>(Frame(0));
        EXPECT_NEAR(Colliders.Starts.Planes[0].Distance, 1.f, 1e-6f);
        EXPECT_NEAR(Colliders.Targets.Planes[0].Distance, 2.f, 1e-6f);
        EXPECT_EQ(Colliders.Starts.Solids[0].Position, glm::vec3(1.f, 0.f, 0.f));
        EXPECT_EQ(Colliders.Targets.Solids[0].Position, glm::vec3(2.f, 0.f, 0.f));
    }
    // With a step they do, and begin there in the next frame. As the update began: not as it ended.
    Run(1);
    EXPECT_EQ(Colliders.Starts.Solids[0].Position, glm::vec3(1.f, 0.f, 0.f));
    Run(1);
    EXPECT_EQ(Colliders.Starts.Solids[0].Position, glm::vec3(2.f, 0.f, 0.f));
    EXPECT_NEAR(Colliders.Starts.Planes[0].Distance, 2.f, 1e-6f);
}

TEST_F(PhysicsSystemTest, ThePublishedCollidersAreRelativeToTheOriginAlsoWhenItMoves) {
    MakeSphereCollider(Transform{{1.f, 2.f, 3.f}});
    Run(1);
    Settings.Origin = {1.f, 0.f, 0.f};
    Run(1);
    EXPECT_VEC3_NEAR(Colliders.Starts.Solids[0].Position, glm::vec3(0.f, 2.f, 3.f), 1e-6f);
    EXPECT_VEC3_NEAR(Colliders.Targets.Solids[0].Position, glm::vec3(0.f, 2.f, 3.f), 1e-6f);
}

TEST(PhysicsSystem, NothingIsLeftOfWhatItPublishedWhenItGoes) {
    entt::registry registry{};
    const auto& state{registry.ctx().emplace<PhysicsState>()};
    const auto& colliders{registry.ctx().emplace<PhysicsColliders>()};
    const auto entity{registry.create()};
    PhysicsFactory::AddRope(registry, entity);
    PhysicsFactory::AddSphereCollider(registry, entity);
    {
        PhysicsSystem system{registry};
        system.Update(registry);
        ASSERT_FALSE(state.Positions.empty());
        ASSERT_FALSE(colliders.Targets.Solids.empty());
    }
    EXPECT_TRUE(state.Positions.empty());
    EXPECT_TRUE(colliders.Targets.Solids.empty());
    EXPECT_TRUE(colliders.Starts.Solids.empty());
}

// ---------------------------------------------------------------------------------------------------------------------
// Cloths
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// 1 m wide and long, 81 particles, 12.5 cm from each other.
constexpr Cloth SmallCloth{.Size = {1.f, 1.f}, .Segments = {8, 8}, .Mass = 0.5f, .Radius = 0.f};

constexpr uint32_t SmallClothColumns{9};

}

TEST_F(PhysicsSystemTest, AClothIsMadeFlatFromItsEdgeAtTheEntity) {
    // Turned by 90 degrees around Y: the X axis of the entity points towards -Z, its Z axis towards X.
    const Transform transform{{1.f, 2.f, 3.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f})};
    const auto cloth{MakeCloth(transform, {.Size = {2.f, 1.f}, .Segments = {4, 2}, .Radius = 0.f})};
    const auto& lines{Frame(0)};

    ASSERT_TRUE(Registry.all_of<ParticleBody>(cloth));
    const auto particles{ParticlesOf(cloth)};
    ASSERT_EQ(particles.size(), 5u * 3u);
    // The sides of the squares, their diagonals, and the second next particles along the rows and the columns.
    EXPECT_EQ(Registry.get<ParticleBody>(cloth).Constraints.Count, (4u * 3u + 2u * 5u) + 2u * (4u * 2u) + (3u * 3u + 1u * 5u));
    EXPECT_EQ(lines.size(), Registry.get<ParticleBody>(cloth).Constraints.Count);
    // The edge along X, centered on the entity.
    EXPECT_VEC3_NEAR(particles[0], glm::vec3(1.f, 2.f, 4.f), 1e-5f);
    EXPECT_VEC3_NEAR(particles[4], glm::vec3(1.f, 2.f, 2.f), 1e-5f);
    // From there along Z.
    EXPECT_VEC3_NEAR(particles[14], glm::vec3(2.f, 2.f, 2.f), 1e-5f);
}

TEST_F(PhysicsSystemTest, AClothHangsFromItsCorners) {
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, SmallCloth)};
    static_cast<void>(Frame(0));
    const auto body{Registry.get<ParticleBody>(cloth)};
    const auto positions{System.GetSolver().GetPositions()};
    const auto constraints{System.GetSolver().GetDistanceConstraints().subspan(body.Constraints.First, body.Constraints.Count)};
    // It swings for a long time, as nothing slows it down: what holds is checked in every frame of 5 seconds.
    auto lowest{3.f};
    auto longest{0.f};
    for (int frame{0}; frame < 300; ++frame) {
        static_cast<void>(Frame(1));
        for (const auto particle : ParticlesOf(cloth)) {
            lowest = std::min(lowest, particle.y);
        }
        // Its threads, the sides of the squares, do not stretch.
        for (const auto& constraint : constraints) {
            if (constraint.Compliance == 0.f) {
                longest = std::max(longest, glm::distance(positions[constraint.First], positions[constraint.Second]) / constraint.RestLength);
            }
        }
    }
    EXPECT_EQ(ParticlesOf(cloth)[0], glm::vec3(-0.5f, 3.f, 0.f));
    EXPECT_EQ(ParticlesOf(cloth)[SmallClothColumns - 1], glm::vec3(0.5f, 3.f, 0.f));
    EXPECT_LT(lowest, 3.f - 0.9f) << "it swings down, almost as far as it is long";
    // Measured: 2.6% at the bottom of the first swing, when the two threads at the pins stop the whole cloth.
    EXPECT_LT(longest, 1.05f);
}

TEST_F(PhysicsSystemTest, ThePinsOfAClothFollowItsEntity) {
    auto pinned{SmallCloth};
    pinned.Pins = ClothPins::Edge;
    const auto cloth{MakeCloth(Transform{}, pinned)};
    static_cast<void>(Frame(1));
    // Dragged up and turned around Y, a little in each frame; TransformSystem does not run meanwhile.
    auto furthest{0.f};
    for (int i{1}; i <= 30; ++i) {
        const auto progress{static_cast<float>(i) / 30.f};
        const Transform transform{{0.f, 2.f * progress, 0.f}, glm::angleAxis(glm::radians(90.f) * progress, glm::vec3{0.f, 1.f, 0.f})};
        TransformUtils::SetRelativeTransform(Registry, cloth, transform);
        static_cast<void>(Frame(1));
        const auto particles{ParticlesOf(cloth)};
        for (uint32_t column{0}; column < SmallClothColumns; ++column) {
            const glm::vec3 local{(static_cast<float>(column) - 4.f) * 0.125f, 0.f, 0.f};
            EXPECT_VEC3_NEAR(particles[column], transform.Position + transform.Rotation * local, 1e-5f) << "frame " << i << ", column " << column;
            // How far each particle is from the pin of its column, against the length of the thread between them.
            for (uint32_t row{1}; row < SmallClothColumns; ++row) {
                const auto threadLength{static_cast<float>(row) * 0.125f};
                furthest = std::max(furthest, glm::distance(particles[row * SmallClothColumns + column], particles[column]) / threadLength);
            }
        }
    }
    // Measured: 5.5% further than the thread is long, at most, pulled at 4 m/s from still while it turns.
    EXPECT_LT(furthest, 1.1f) << "the rest hangs from them";
}

TEST_F(PhysicsSystemTest, AClothThatNothingHoldsFallsOntoTheFloorAndLiesOnIt) {
    MakeFloor();
    auto loose{SmallCloth};
    loose.Pins = ClothPins::None;
    loose.Radius = 0.02f;
    const auto cloth{MakeCloth(Transform{{0.f, 0.5f, 0.f}}, loose)};
    Run(120);
    const auto particles{ParticlesOf(cloth)};
    for (const auto particle : particles) {
        ASSERT_NEAR(particle.y, 0.02f, 1e-3f) << "on the floor, with its thickness";
    }
    EXPECT_NEAR(glm::distance(particles.front(), particles.back()), std::sqrt(2.f), 1e-3f) << "as flat as it was made";
}

TEST_F(PhysicsSystemTest, AClothThatFallsInAHeapStaysOutOfItselfUnlessItIsToldNotTo) {
    MakeFloor();
    // Let go nearly upright over the floor, it lands on an edge and falls in a heap.
    Cloth falling{.Size = {1.f, 1.f}, .Segments = {10, 10}, .Mass = 0.5f, .Pins = ClothPins::None};
    ASSERT_TRUE(falling.CollidesWithItself);
    const auto upright{glm::angleAxis(glm::radians(85.f), glm::vec3{1.f, 0.f, 0.f})};
    const auto cloth{MakeCloth(Transform{{0.f, 1.2f, 0.f}, upright}, falling)};
    falling.CollidesWithItself = false;
    const auto through{MakeCloth(Transform{{5.f, 1.2f, 0.f}, upright}, falling)};
    Run(240);

    // Of how far two particles are kept (as its squares are large), how far the two that are the closest are: of the ones that
    // are not next to each other on a thread.
    const auto closest{[&](const entt::entity entity) {
        const auto particles{ParticlesOf(entity)};
        auto least{1.f};
        for (uint32_t i{0}; i < particles.size(); ++i) {
            for (auto j{i + 1}; j < particles.size(); ++j) {
                const auto apart{glm::abs(glm::ivec2{i % 11, i / 11} - glm::ivec2{j % 11, j / 11})};
                if (apart.x + apart.y > 1) {
                    least = std::min(least, glm::distance(particles[i], particles[j]) / 0.1f);
                }
            }
        }
        return least;
    }};
    EXPECT_GT(closest(cloth), 0.9f);
    EXPECT_LT(closest(through), 0.3f) << "the one that goes through itself does";
}

TEST_F(PhysicsSystemTest, TheParticlesOfAClothAreKeptAsFarAsTheShorterSideOfItsSquares) {
    // Squares of 2 cm by 20: kept 2 cm apart, the particles of the cloth as it is made that are near enough to be checked (6 cm,
    // with what they travel in a step) are the ones of a row that are 4 and 6 cm apart, 17 pairs in each of the 10 rows that are
    // not fixed. Kept 20 cm apart, the ones of the other rows would be too: thousands of pairs.
    const auto cloth{MakeCloth(Transform{}, {.Size = {0.2f, 2.f}, .Segments = {10, 10}, .Pins = ClothPins::Edge})};
    Run(1);
    ASSERT_TRUE(Registry.all_of<ParticleBody>(cloth));
    EXPECT_GT(System.GetSolver().GetCandidatePairCount(), 0u);
    EXPECT_LE(System.GetSolver().GetCandidatePairCount(), 170u);
}

TEST_F(PhysicsSystemTest, ARopeThatCollidesWithItselfDoesNotFallIntoItself) {
    MakeFloor();
    // Made downwards from 30 cm over the floor, 2 m long: most of it is under the floor, comes out of it where it is, and heaps
    // up there on itself.
    constexpr Rope long_{.Length = 2.f, .Segments = 20, .Mass = 0.5f, .Radius = 0.02f, .CollidesWithItself = true};
    auto through{long_};
    through.CollidesWithItself = false;
    const auto down{glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 0.f, 1.f})};
    const auto rope{Registry.create()};
    TransformUtils::AddTransform(Registry, rope, Transform{{0.f, 0.3f, 0.f}, down});
    PhysicsFactory::AddRope(Registry, rope, long_);
    const auto other{Registry.create()};
    TransformUtils::AddTransform(Registry, other, Transform{{0.f, 0.3f, 5.f}, down});
    PhysicsFactory::AddRope(Registry, other, through);
    // Of the length of a segment, how far the two particles that are the closest are: of the ones that no segment links.
    const auto closest{[&](const entt::entity entity) {
        const auto particles{ParticlesOf(entity)};
        auto least{1.f};
        for (auto i{0uz}; i < particles.size(); ++i) {
            for (auto j{i + 2}; j < particles.size(); ++j) {
                least = std::min(least, glm::distance(particles[i], particles[j]) / 0.1f);
            }
        }
        return least;
    }};
    auto least{1.f};
    auto leastOfTheOther{1.f};
    for (int frame{0}; frame < 240; ++frame) {
        Run(1);
        least = std::min(least, closest(rope));
        leastOfTheOther = std::min(leastOfTheOther, closest(other));
    }
    // Measured: 0.79 at the least, and 0.98 when it lies; the other one is all in one place.
    EXPECT_GT(least, 0.6f);
    EXPECT_GT(closest(rope), 0.9f);
    EXPECT_LT(leastOfTheOther, 0.1f) << "the one that goes through itself does";
}

// ---------------------------------------------------------------------------------------------------------------------
// An object whose description changes, or goes
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(PhysicsSystemTest, AClothIsMadeAgainWhenItsDescriptionIsReplaced) {
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, SmallCloth)};
    Run(30);
    const auto before{Registry.get<ParticleBody>(cloth)};
    ASSERT_EQ(before.Particles.Count, 81u);
    ASSERT_LT(ParticlesOf(cloth).back().y, 1.9f) << "it has fallen from where it was made";

    // Larger, with fewer squares: as a new cloth, there.
    PhysicsFactory::AddCloth(Registry, cloth, {.Size = {2.f, 3.f}, .Segments = {4, 6}, .Pins = ClothPins::Edge});
    Run(1);
    const auto body{Registry.get<ParticleBody>(cloth)};
    EXPECT_EQ(body.Particles.Count, 35u);
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], glm::vec3(-1.f, 2.f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[4], glm::vec3(1.f, 2.f, 0.f), 1e-5f);
    // Flat, 3 m from its entity along Z, but for what it fell in a step.
    EXPECT_VEC3_NEAR(ParticlesOf(cloth).back(), glm::vec3(1.f, 2.f, 3.f), 0.01f);
    // The places of the one it was are free: it took the first of them, and the next object takes others.
    EXPECT_EQ(body.Particles.First, before.Particles.First);
    const auto rope{MakeRope({5.f, 0.f, 0.f})};
    Run(1);
    EXPECT_EQ(Registry.get<ParticleBody>(rope).Particles.First, before.Particles.First + 35);
}

TEST_F(PhysicsSystemTest, ARopeAndLooseParticlesAreMadeAgainWhenTheirDescriptionIsReplaced) {
    const auto rope{MakeRope({0.f, 2.f, 0.f})};
    const auto loose{MakeLooseParticles({5.f, 2.f, 0.f})};
    Run(5);
    ASSERT_EQ(ParticlesOf(rope).size(), 5u);
    ASSERT_EQ(ParticlesOf(loose).size(), 27u);
    // Replaced in the registry, in either way: both are seen.
    Registry.replace<Rope>(rope, Rope{.Length = 1.f, .Segments = 10, .Mass = 1.f, .Radius = 0.f});
    Registry.patch<LooseParticles>(loose, [](LooseParticles& particles) { particles.Counts = {2, 1, 1}; });
    Run(1);
    EXPECT_EQ(ParticlesOf(rope).size(), 11u);
    EXPECT_NEAR(ParticlesOf(rope).back().x, 1.f, 0.01f) << "straight along X, from its entity";
    EXPECT_EQ(ParticlesOf(loose).size(), 2u);
}

TEST_F(PhysicsSystemTest, WritingIntoADescriptionDoesNothing) {
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, SmallCloth)};
    Run(5);
    // Nothing sees it: the registry is not told.
    Registry.get<Cloth>(cloth).Segments = {2, 2};
    Run(5);
    EXPECT_EQ(Registry.get<ParticleBody>(cloth).Particles.Count, 81u);
}

TEST_F(PhysicsSystemTest, AnObjectWhoseDescriptionIsRemovedGoes) {
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, SmallCloth)};
    const auto rope{MakeRope({5.f, 2.f, 0.f})};
    Run(5);
    const auto particles{Registry.get<ParticleBody>(cloth).Particles};
    Registry.remove<Cloth>(cloth);
    const auto& lines{Frame(1)};
    EXPECT_FALSE(Registry.all_of<ParticleBody>(cloth));
    EXPECT_TRUE(Registry.all_of<ParticleBody>(rope));
    // Only the 4 segments of the rope are drawn.
    EXPECT_EQ(lines.size(), 4u);
    // Its entity is still there, and moving it moves nothing; its places go to the next object.
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{9.f, 9.f, 9.f}});
    const auto other{MakeLooseParticles({0.f, 5.f, 0.f})};
    Run(2);
    EXPECT_EQ(Registry.get<ParticleBody>(other).Particles.First, particles.First);
    EXPECT_NEAR(ParticlesOf(other)[0].y, 5.f, 0.5f);
}

TEST_F(PhysicsSystemTest, AClothThatIsTeleportedIsMadeAgainAndForgotten) {
    // Kept out of itself and held: what remembers where its entity was goes with its particles, and comes back with the new ones.
    ASSERT_TRUE(SmallCloth.CollidesWithItself);
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, SmallCloth)};
    Run(5);
    auto through{SmallCloth};
    through.CollidesWithItself = false;
    PhysicsFactory::AddCloth(Registry, cloth, through);
    Run(1);
    // Jerked by its pins, not teleported: see AClothThatGoesThroughItselfIsPulledByItsPinsWhenItsEntityJumps.
    const auto lowest{ParticlesOf(cloth).back()};
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.f, 2.f, 30.f}});
    Run(1);
    EXPECT_LT(glm::distance(ParticlesOf(cloth).back(), lowest), 25.f);
    // And kept out of itself again: teleported.
    PhysicsFactory::AddCloth(Registry, cloth, SmallCloth);
    Run(1);
    const auto made{ParticlesOf(cloth).back()};
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.f, 2.f, 60.f}});
    Run(1);
    EXPECT_NEAR(ParticlesOf(cloth).back().z - made.z, 30.f, 0.1f);
}

// ---------------------------------------------------------------------------------------------------------------------
// What the entity of a cloth does faster than the cloth can follow
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// How far the particle that is the furthest from where it is expected is from there.
float FurthestFrom(const std::span<const glm::vec3> particles, const std::span<const glm::vec3> expected) {
    auto furthest{0.f};
    for (auto i{0uz}; i < particles.size(); ++i) {
        furthest = std::max(furthest, glm::distance(particles[i], expected[i]));
    }
    return furthest;
}

// Where the particles would be, had they moved as a whole with their entity from one place to the other.
std::vector<glm::vec3> Teleported(const std::span<const glm::vec3> particles, const Transform& from, const Transform& to) {
    std::vector<glm::vec3> teleported{};
    for (const auto particle : particles) {
        teleported.push_back(to.Position + to.Rotation * (glm::conjugate(from.Rotation) * (particle - from.Position)));
    }
    return teleported;
}

}

// In these, a cloth and its twin, 5 m from it: the same cloth, which does the same, and whose entity stays where it is. They are
// let go flat, and still swing when the entity of the first one moves.
const Transform ClothPlace{{0.f, 2.f, 0.f}};
const Transform TwinPlace{{0.f, 2.f, 5.f}};

TEST_F(PhysicsSystemTest, AClothKeptOutOfItselfGoesWithItsEntityThatJumpsAsItIs) {
    ASSERT_TRUE(SmallCloth.CollidesWithItself);
    const auto cloth{MakeCloth(ClothPlace, SmallCloth)};
    const auto twin{MakeCloth(TwinPlace, SmallCloth)};
    Run(60);
    ASSERT_LT(FurthestFrom(ParticlesOf(cloth), Teleported(ParticlesOf(twin), TwinPlace, ClothPlace)), 0.01f);
    // Somewhere else, turned around: all at once.
    const Transform after{{3.f, 1.f, -2.f}, glm::angleAxis(glm::radians(120.f), glm::vec3{0.f, 1.f, 0.f})};
    TransformUtils::SetRelativeTransform(Registry, cloth, after);
    Run(1);
    // As its twin is, there: but for what its pins pull it by in a step, 6.25 cm at the most (threads of 12.5 cm, 10 substeps).
    EXPECT_LT(FurthestFrom(ParticlesOf(cloth), Teleported(ParticlesOf(twin), TwinPlace, after)), 0.07f);
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], after.Position + after.Rotation * glm::vec3(-0.5f, 0.f, 0.f), 1e-5f) << "its pin is at its entity";
    // Nothing threw it: as fast as its twin, but for the pull of its pins, which is 3.75 m/s (6.25 cm in a step).
    const auto velocities{System.GetSolver().GetVelocities()};
    const auto first{Registry.get<ParticleBody>(cloth).Particles.First};
    const auto firstOfTwin{Registry.get<ParticleBody>(twin).Particles.First};
    for (uint32_t i{0}; i < SmallClothColumns * SmallClothColumns; ++i) {
        ASSERT_LT(glm::length(velocities[first + i]), glm::length(velocities[firstOfTwin + i]) + 4.f) << "particle " << i;
    }
}

TEST_F(PhysicsSystemTest, AClothThatGoesThroughItselfIsPulledByItsPinsWhenItsEntityJumps) {
    auto through{SmallCloth};
    through.CollidesWithItself = false;
    const auto cloth{MakeCloth(ClothPlace, through)};
    const auto twin{MakeCloth(TwinPlace, through)};
    Run(60);
    const Transform after{{3.f, 1.f, -2.f}, glm::angleAxis(glm::radians(120.f), glm::vec3{0.f, 1.f, 0.f})};
    TransformUtils::SetRelativeTransform(Registry, cloth, after);
    Run(1);
    // Nothing limits how fast its particles go: jerked there by its threads, and not as it was.
    EXPECT_GT(FurthestFrom(ParticlesOf(cloth), Teleported(ParticlesOf(twin), TwinPlace, after)), 0.5f);
}

TEST_F(PhysicsSystemTest, AClothIsPulledByItsPinsByWhatItsEntityDoesSlowly) {
    const auto cloth{MakeCloth(ClothPlace, SmallCloth)};
    const auto twin{MakeCloth(TwinPlace, SmallCloth)};
    Run(60);
    // How far the middle of its free edge, the furthest from its pins, is from where the one of its twin is, along X.
    const auto ahead{[&] { return ParticlesOf(cloth)[76].x - ParticlesOf(twin)[76].x; }};
    // 5 cm in a step, 3 m/s: what its pins may pull it by is a little more, 6.25 cm.
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.05f, 2.f, 0.f}});
    Run(1);
    EXPECT_NEAR(ParticlesOf(cloth)[0].x, -0.45f, 1e-5f) << "its pin went";
    EXPECT_LT(std::abs(ahead()), 0.01f) << "its other edge has not felt it yet";
    // Faster, 30 cm in a step: 6.25 are pulled, the rest teleports all of it.
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.35f, 2.f, 0.f}});
    Run(1);
    EXPECT_NEAR(ParticlesOf(cloth)[0].x, -0.15f, 1e-5f);
    EXPECT_NEAR(ahead(), 0.3f - 0.0625f, 0.01f);
}

TEST_F(PhysicsSystemTest, AClothGoesWithItsEntityThatWasMovedWhileNoStepWasMade) {
    const auto cloth{MakeCloth(ClothPlace, SmallCloth)};
    const auto twin{MakeCloth(TwinPlace, SmallCloth)};
    Run(60);
    const std::vector<glm::vec3> before(ParticlesOf(cloth).begin(), ParticlesOf(cloth).end());
    // As in the editor, while the simulation is paused: a little in each frame, far in the end.
    Transform after{ClothPlace};
    for (int frame{1}; frame <= 20; ++frame) {
        after = Transform{{0.2f * static_cast<float>(frame), 2.f, 0.f}};
        TransformUtils::SetRelativeTransform(Registry, cloth, after);
        static_cast<void>(Frame(0));
    }
    EXPECT_LT(FurthestFrom(ParticlesOf(cloth), before), 1e-6f) << "nothing moves without a step";
    Run(1);
    EXPECT_LT(FurthestFrom(ParticlesOf(cloth), Teleported(ParticlesOf(twin), TwinPlace, after)), 0.07f);
}

TEST_F(PhysicsSystemTest, MovingTheOriginDoesNotTeleportTheCloths) {
    const auto cloth{MakeCloth(ClothPlace, SmallCloth)};
    Run(60);
    const std::vector<glm::vec3> before(ParticlesOf(cloth).begin(), ParticlesOf(cloth).end());
    Settings.Origin = {30.f, -10.f, 20.f};
    Run(1);
    // In the space of the solver, which moved; and what it does in a step.
    std::vector<glm::vec3> expected{};
    expected.reserve(before.size());
    for (const auto particle : before) {
        expected.push_back(particle - Settings.Origin);
    }
    EXPECT_LT(FurthestFrom(ParticlesOf(cloth), expected), 0.1f);
}

// ---------------------------------------------------------------------------------------------------------------------
// The fixed particles of an object whose entity is in a collider
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// 2 cm thick, held by the two ends of its first row: particles 0 and 8, half a meter on each side of its entity.
constexpr Cloth ThickCloth{.Size = {1.f, 1.f}, .Segments = {8, 8}, .Mass = 0.5f, .Radius = 0.02f};

}

TEST_F(PhysicsSystemTest, TheFixedParticlesOfAClothStopAtTheFloorThatItsEntityGoesUnder) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 1.f, 0.f}}, ThickCloth)};
    Run(10);
    // Down, a little in each frame, to a meter under the floor.
    for (int frame{1}; frame <= 40; ++frame) {
        TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.3f, 1.f - 0.05f * static_cast<float>(frame), 0.f}});
        Run(1);
        for (const auto particle : ParticlesOf(cloth)) {
            ASSERT_GT(particle.y, 0.019f) << "frame " << frame << ": nothing of it is under the floor";
        }
    }
    // On the floor, over where the entity is, as far from each other as they are.
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], glm::vec3(-0.2f, 0.02f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[8], glm::vec3(0.8f, 0.02f, 0.f), 1e-5f);
    // Back up: at its entity again.
    for (int frame{1}; frame <= 40; ++frame) {
        TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.3f, -1.f + 0.05f * static_cast<float>(frame), 0.f}});
        Run(1);
    }
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], glm::vec3(-0.2f, 1.f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[8], glm::vec3(0.8f, 1.f, 0.f), 1e-5f);
}

TEST_F(PhysicsSystemTest, AClothWhoseEntityJumpsFarUnderAFloorIsTeleportedAsFarAsTheFloor) {
    MakeFloor();
    ASSERT_TRUE(ThickCloth.CollidesWithItself);
    const auto cloth{MakeCloth(Transform{{0.f, 1.5f, 0.f}}, ThickCloth)};
    Run(60);
    // 5 m under the floor, all at once: teleported with its entity as far as its fixed particles go, which is the floor. Teleported all the
    // way and pulled back up by its fixed particles, it would be 5 m under it.
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.f, -5.f, 0.f}});
    Run(1);
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], glm::vec3(-0.5f, 0.02f, 0.f), 1e-5f);
    for (const auto particle : ParticlesOf(cloth)) {
        // As long as it is, under its fixed particles, at the most.
        ASSERT_GT(particle.y, -1.1f);
    }
}

TEST_F(PhysicsSystemTest, TheFixedParticlesOfAnObjectAreTakenOutOfAColliderByTheSame) {
    MakeFloor();
    // Tilted one way and the other, a little over the floor: one end of its first row 15 cm under it, the other 35 cm over it.
    // The first of its fixed particles is the lower one, and then the second.
    for (const auto degrees : {30.f, -30.f}) {
        SCOPED_TRACE(degrees);
        const Transform tilted{{degrees, 0.1f, 0.f}, glm::angleAxis(glm::radians(degrees), glm::vec3{0.f, 0.f, 1.f})};
        const auto cloth{MakeCloth(tilted, ThickCloth)};
        Run(2);
        const auto first{tilted.Position + tilted.Rotation * glm::vec3{-0.5f, 0.f, 0.f}};
        const auto second{tilted.Position + tilted.Rotation * glm::vec3{0.5f, 0.f, 0.f}};
        const auto lowest{std::min(first.y, second.y)};
        ASSERT_NEAR(lowest, -0.15f, 1e-5f);
        // The lower one on the floor, and the other as much higher as it is.
        const glm::vec3 up{0.f, 0.02f - lowest, 0.f};
        EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], first + up, 1e-5f);
        EXPECT_VEC3_NEAR(ParticlesOf(cloth)[8], second + up, 1e-5f);
    }
}

TEST_F(PhysicsSystemTest, TheFixedParticlesOfWhatDoesNotCollideGoUnderAFloor) {
    MakeFloor();
    ASSERT_EQ(SmallCloth.Radius, 0.f);
    const auto cloth{MakeCloth(Transform{{0.f, 1.f, 0.f}}, SmallCloth)};
    const auto rope{MakeRope({3.f, 1.f, 0.f})};
    Run(2);
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.f, -1.f, 0.f}});
    TransformUtils::SetRelativeTransform(Registry, rope, Transform{{3.f, -1.f, 0.f}});
    Run(1);
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], glm::vec3(-0.5f, -1.f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(ParticlesOf(rope)[0], glm::vec3(3.f, -1.f, 0.f), 1e-5f);
}

TEST_F(PhysicsSystemTest, TheFixedParticleOfARopeThatCollidesStopsAtAFloor) {
    MakeFloor();
    const auto rope{MakeRope({0.f, 1.f, 0.f}, {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.05f})};
    Run(2);
    TransformUtils::SetRelativeTransform(Registry, rope, Transform{{0.f, -1.f, 0.f}});
    Run(1);
    EXPECT_VEC3_NEAR(ParticlesOf(rope)[0], glm::vec3(0.f, 0.05f, 0.f), 1e-5f);
}

TEST_F(PhysicsSystemTest, TheFixedParticlesOfAClothAreTakenOutOfABoxAndOfASphere) {
    // In a box, 10 cm under its top: out of the top, which is the nearest side.
    MakeBoxCollider(Transform{{0.f, 0.f, 0.f}}, glm::vec3{1.f});
    const auto inBox{MakeCloth(Transform{{0.f, 0.9f, 0.f}}, ThickCloth)};
    // In a sphere of a meter, off its center: out of it, each at least as far from its surface as the cloth is thick.
    MakeSphereCollider(Transform{{10.f, 0.f, 0.f}}, 1.f);
    const auto inSphere{MakeCloth(Transform{{10.2f, 0.5f, 0.f}}, ThickCloth)};
    Run(2);
    EXPECT_VEC3_NEAR(ParticlesOf(inBox)[0], glm::vec3(-0.5f, 1.02f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(ParticlesOf(inBox)[8], glm::vec3(0.5f, 1.02f, 0.f), 1e-5f);
    constexpr glm::vec3 center{10.f, 0.f, 0.f};
    EXPECT_GT(glm::distance(ParticlesOf(inSphere)[0], center), 1.02f - 1e-4f);
    EXPECT_GT(glm::distance(ParticlesOf(inSphere)[8], center), 1.02f - 1e-4f);
    EXPECT_NEAR(glm::distance(ParticlesOf(inSphere)[0], ParticlesOf(inSphere)[8]), 1.f, 1e-5f) << "as far from each other as they are";
}

TEST_F(PhysicsSystemTest, AFloorThatRisesOverTheFixedParticlesOfAClothTakesThemUp) {
    const auto floor{MakeFloor(Transform{{0.f, -1.f, 0.f}})};
    const auto cloth{MakeCloth(Transform{{0.f, 0.5f, 0.f}}, ThickCloth)};
    Run(5);
    for (int frame{1}; frame <= 40; ++frame) {
        TransformUtils::SetRelativeTransform(Registry, floor, Transform{{0.f, -1.f + 0.05f * static_cast<float>(frame), 0.f}});
        Run(1);
    }
    // The floor is a meter up, half a meter over the entity of the cloth.
    EXPECT_VEC3_NEAR(ParticlesOf(cloth)[0], glm::vec3(-0.5f, 1.02f, 0.f), 1e-5f);
    for (const auto particle : ParticlesOf(cloth)) {
        ASSERT_GT(particle.y, 1.019f);
    }
}

TEST_F(PhysicsSystemTest, WhatTakesThePlaceOfAClothThatWasTeleportedIsNot) {
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, SmallCloth)};
    Run(10);
    const auto particles{Registry.get<ParticleBody>(cloth).Particles};
    Registry.destroy(cloth);
    // The same places, for a cloth that goes through itself, and whose entity is where the other one was not.
    auto through{SmallCloth};
    through.CollidesWithItself = false;
    const auto other{MakeCloth(Transform{{50.f, 2.f, 0.f}}, through)};
    Run(1);
    ASSERT_EQ(Registry.get<ParticleBody>(other).Particles.First, particles.First);
    EXPECT_NEAR(ParticlesOf(other).back().x, 50.5f, 0.01f) << "where it was made";
    EXPECT_NEAR(ParticlesOf(other).back().y, 2.f, 0.01f);
}

TEST_F(PhysicsSystemTest, AClothThatIsMovedFastOverAFloorLooksForNoPairs) {
    // Its particles do not collide with each other, and there is nothing else: moving it fast made every one of them look around all
    // along its path, among the paths of the others (measured: from 8 ms a step to 50, and to 1 second with the floor, in Debug).
    MakeFloor(Transform{{0.f, -1.5f, 0.f}});
    auto thick{SmallCloth};
    thick.Radius = 0.02f;
    const auto cloth{MakeCloth(Transform{{0.f, 1.f, 0.f}}, thick)};
    Run(30);
    for (int frame{1}; frame <= 10; ++frame) {
        // Half a meter in each frame.
        TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{0.5f * static_cast<float>(frame), 1.f, 0.f}});
        Run(1);
        ASSERT_EQ(System.GetSolver().GetCandidateParticleCount(), 0u) << "frame " << frame;
    }
}

TEST_F(PhysicsSystemTest, AHangingClothNeverGainsEnergy) {
    // Made at the height of its pins, still: all the energy it will ever have is what it has there, which is none.
    const auto cloth{MakeCloth(Transform{}, SmallCloth)};
    static_cast<void>(Frame(0));
    const auto [first, count]{Registry.get<ParticleBody>(cloth).Particles};
    const auto mass{SmallCloth.Mass / static_cast<float>(count)};
    for (int frame{0}; frame < 600; ++frame) {
        static_cast<void>(Frame(1));
        const auto positions{System.GetSolver().GetPositions().subspan(first, count)};
        const auto velocities{System.GetSolver().GetVelocities().subspan(first, count)};
        auto energy{0.f};
        for (uint32_t i{0}; i < count; ++i) {
            energy += mass * (9.81f * positions[i].y + 0.5f * glm::dot(velocities[i], velocities[i]));
        }
        ASSERT_LT(energy, 1e-3f) << "frame " << frame;
    }
}

TEST_F(PhysicsSystemTest, TheFixedParticlesOfAClothThatIsGoneHoldNothing) {
    auto pinned{SmallCloth};
    pinned.Pins = ClothPins::Edge;
    const auto cloth{MakeCloth(Transform{}, pinned)};
    Run(2);
    const auto places{Registry.get<ParticleBody>(cloth).Particles};
    // Its entity stays where it is, without the cloth.
    Registry.remove<Cloth, ParticleBody>(cloth);

    // As many particles as the cloth had: they take their places, where its pins were.
    const auto block{MakeLooseParticles({0.f, 0.f, 0.f}, {.Counts = {9, 9, 1}, .Radius = 0.01f, .Mass = 0.1f})};
    static_cast<void>(Frame(0));
    ASSERT_EQ(Registry.get<ParticleBody>(block).Particles.First, places.First);
    const std::vector<glm::vec3> before{ParticlesOf(block).begin(), ParticlesOf(block).end()};
    Run(30);
    const auto after{ParticlesOf(block)};
    for (auto i{0uz}; i < before.size(); ++i) {
        ASSERT_LT(after[i].y, before[i].y - 1.f) << "particle " << i << " does not fall";
    }
}

TEST_F(PhysicsSystemTest, AClothThatCannotBeMadeIsLeftAlone) {
    const auto cloth{MakeCloth(Transform{}, {.Segments = {0, 4}})};
    EXPECT_TRUE(Frame(1).empty());
    EXPECT_FALSE(Registry.all_of<ParticleBody>(cloth));
}

// ---------------------------------------------------------------------------------------------------------------------
// The substeps of a step in which a collider goes faster than an object can follow
// ---------------------------------------------------------------------------------------------------------------------

// In these, a cloth that is kept out of itself, of particles 12.5 cm from each other: they go 2.5 cm in a substep at the most,
// which is 25 cm in a step of the usual 10 substeps. It hangs 2 m up, by two corners: its particles are within 1.2 m of there.

namespace {

const Transform HangingPlace{{0.f, 2.f, 0.f}};

}

TEST_F(PhysicsSystemTest, AStepInWhichAColliderGoesFurtherThanAClothMayHasTheSubstepsInWhichItDoesNot) {
    MakeCloth(HangingPlace, SmallCloth);
    const auto box{MakeBoxCollider(Transform{{0.f, 1.f, -1.f}})};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(2);
    EXPECT_EQ(substeps(), 10u);

    // 20 cm in a step: no further than the cloth may.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -0.8f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);
    // 26 cm: 10.4 times what the cloth does in a substep.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -0.54f}});
    Run(1);
    EXPECT_EQ(substeps(), 11u);
    // 48 cm: 19.2 times.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -0.06f}});
    Run(1);
    EXPECT_EQ(substeps(), 20u);
    // The step after, in which the box is where it went: the usual ones.
    Run(1);
    EXPECT_EQ(substeps(), 10u);
}

TEST_F(PhysicsSystemTest, AStepHasNoMoreSubstepsThanTheMostOfTheSettings) {
    MakeCloth(HangingPlace, SmallCloth);
    const auto box{MakeBoxCollider(Transform{{0.f, 1.f, -1.f}})};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(1);
    ASSERT_EQ(Settings.MaxSubsteps, 30u);
    // 2 m in a step: 80 substeps would do.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, 1.f}});
    Run(1);
    EXPECT_EQ(substeps(), 30u);

    Settings.MaxSubsteps = 12;
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -1.f}});
    Run(1);
    EXPECT_EQ(substeps(), 12u);

    // No more than the usual ones, or fewer: every step has the usual ones.
    for (const auto most : {10u, 3u, 0u}) {
        Settings.MaxSubsteps = most;
        TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, most == 3u ? -1.f : 1.f}});
        Run(1);
        EXPECT_EQ(substeps(), 10u) << "the most: " << most;
    }
}

TEST_F(PhysicsSystemTest, OnlyTheCollidersThatComeNearAnObjectAddSubsteps) {
    const auto cloth{MakeCloth(HangingPlace, SmallCloth)};
    const auto box{MakeBoxCollider(Transform{{20.f, 1.f, 0.f}})};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(1);
    // 2 m in a step, 20 m from the cloth.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{20.f, 1.f, 2.f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);
    // From there to as far on the other side: by the cloth, on its way.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{-20.f, 1.f, 0.5f}});
    Run(1);
    EXPECT_EQ(substeps(), 30u);
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{-20.f, 1.f, 2.5f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);

    // Where the entity of the cloth is going counts too: it jumps next to the box, which goes 48 cm in that step.
    TransformUtils::SetRelativeTransform(Registry, cloth, Transform{{-20.f, 2.f, 2.f}});
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{-20.f, 1.f, 2.02f}});
    Run(1);
    EXPECT_EQ(substeps(), 20u);
    // And where it was no longer does.
    const auto other{MakeBoxCollider(Transform{{0.f, 1.f, 0.f}})};
    Run(1);
    TransformUtils::SetRelativeTransform(Registry, other, Transform{{0.f, 1.f, 2.f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);
}

TEST_F(PhysicsSystemTest, AFastColliderAddsNoSubstepsForWhatIsNotKeptOutOfItself) {
    auto through{SmallCloth};
    through.CollidesWithItself = false;
    MakeCloth(HangingPlace, through);
    MakeRope({0.f, 2.f, 0.5f});
    MakeLooseParticles({0.f, 3.f, 0.f});
    const auto box{MakeBoxCollider(Transform{{0.f, 1.f, -1.f}})};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(1);
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, 1.f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);

    // A rope that is kept out of itself, of particles 50 cm from each other: they go a meter in a step. 1.25 m is 12.5 times
    // what they do in a substep.
    MakeRope({0.f, 2.f, -0.5f}, {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.f, .CollidesWithItself = true});
    Run(1);
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, 0.f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u) << "a meter: no further than the rope may";
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, 1.25f}});
    Run(1);
    EXPECT_EQ(substeps(), 13u);
}

TEST_F(PhysicsSystemTest, TheObjectWhoseParticlesGoTheLeastFarSaysHowManySubsteps) {
    MakeRope({0.f, 2.f, -0.5f}, {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.f, .CollidesWithItself = true});
    const auto cloth{MakeCloth(HangingPlace, SmallCloth)};
    const auto box{MakeBoxCollider(Transform{{0.f, 1.f, -1.f}})};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(1);
    // 48 cm: 4.8 times what the rope does in a substep, 19.2 times what the cloth does.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -0.52f}});
    Run(1);
    EXPECT_EQ(substeps(), 20u);

    // Until the cloth goes.
    Registry.destroy(cloth);
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -0.04f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);
}

TEST_F(PhysicsSystemTest, EveryColliderAddsSubstepsForAnObjectThatNothingHolds) {
    // It falls, and nothing says where it is: the ones of the GPU are not read back.
    auto loose{SmallCloth};
    loose.Pins = ClothPins::None;
    const auto cloth{MakeCloth(HangingPlace, loose)};
    const auto box{MakeBoxCollider(Transform{{500.f, 1.f, 0.f}})};
    const auto floor{MakeFloor(Transform{{0.f, -50.f, 0.f}})};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(1);
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{500.f, 1.f, 0.48f}});
    Run(1);
    EXPECT_EQ(substeps(), 20u);
    // A plane, by how far it goes along its normal: 30 cm is 12 times.
    TransformUtils::SetRelativeTransform(Registry, floor, Transform{{0.f, -49.7f, 0.f}});
    Run(1);
    EXPECT_EQ(substeps(), 12u);

    // Until it goes.
    Registry.destroy(cloth);
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{500.f, 1.f, 0.f}});
    TransformUtils::SetRelativeTransform(Registry, floor, Transform{{0.f, -50.f, 0.f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);
}

TEST_F(PhysicsSystemTest, AColliderThatTurnsGoesAsFarAsItsFurthestPointDoes) {
    MakeCloth(HangingPlace, SmallCloth);
    // Its corners are 0.866 m from its center.
    const auto box{MakeBoxCollider(Transform{{0.f, 1.f, -1.f}})};
    const auto ball{MakeSphereCollider(Transform{{0.f, 1.f, 1.5f}})};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(1);
    // By 30 degrees: 0.5236 * 0.866 = 45.3 cm, 18.1 times what the cloth does in a substep.
    const auto turned{glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 1.f, 0.f})};
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -1.f}, turned});
    Run(1);
    EXPECT_EQ(substeps(), 19u);
    // With how far its center goes: 10 cm more, 22.1 times.
    TransformUtils::SetRelativeTransform(Registry, box, Transform{{0.f, 1.f, -0.9f}, glm::quat{0.f, 0.f, 0.f, 1.f}});
    Run(1);
    EXPECT_EQ(substeps(), 23u);

    // A sphere that turns pushes nothing: only how far it goes counts.
    TransformUtils::SetRelativeTransform(Registry, ball, Transform{{0.f, 1.f, 1.5f}, turned});
    Run(1);
    EXPECT_EQ(substeps(), 10u);
    TransformUtils::SetRelativeTransform(Registry, ball, Transform{{0.f, 1.26f, 1.5f}, glm::quat{0.f, 0.f, 0.f, 1.f}});
    Run(1);
    EXPECT_EQ(substeps(), 11u);
}

TEST_F(PhysicsSystemTest, APlaneGoesAsFarAsItDoesWhereTheObjectIs) {
    MakeCloth(HangingPlace, SmallCloth);
    const auto floor{MakeFloor()};
    const auto substeps{[&] { return System.GetSolver().GetSettings().Substeps; }};
    Run(1);
    // Up by 30 cm: 12 times what the cloth does in a substep.
    TransformUtils::SetRelativeTransform(Registry, floor, Transform{{0.f, 0.3f, 0.f}});
    Run(1);
    EXPECT_EQ(substeps(), 12u);
    // Along itself: nowhere.
    TransformUtils::SetRelativeTransform(Registry, floor, Transform{{5.f, 0.3f, 3.f}});
    Run(1);
    EXPECT_EQ(substeps(), 10u);
    // Turned by 4 degrees around a point that is 3 m from the cloth across the turn: 21 cm where the cloth hangs, which the
    // cloth may do, and 18 more where it may reach.
    TransformUtils::SetRelativeTransform(Registry, floor, Transform{{5.f, 0.3f, 3.f}, glm::angleAxis(glm::radians(4.f), glm::vec3{1.f, 0.f, 0.f})});
    Run(1);
    EXPECT_GT(substeps(), 10u);
    EXPECT_LT(substeps(), 30u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Contacts
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(PhysicsSystemTest, LooseParticlesAreMadeAroundTheirEntity) {
    const auto block{MakeLooseParticles({1.f, 2.f, 3.f})};
    static_cast<void>(Frame(0));
    const auto particles{ParticlesOf(block)};
    ASSERT_EQ(particles.size(), 27u);
    glm::vec3 center{0.f};
    for (const auto particle : particles) {
        center += particle / 27.f;
    }
    EXPECT_VEC3_NEAR(center, glm::vec3(1.f, 2.f, 3.f), 1e-5f);
    EXPECT_EQ(System.GetSolver().GetCandidatePairCount(), 0u) << "made apart from each other";
}

TEST_F(PhysicsSystemTest, LooseParticlesFallOntoAFloorAndStayOnIt) {
    MakeFloor();
    const auto block{MakeLooseParticles({0.f, 2.f, 0.f})};
    Run(180);
    for (const auto particle : ParticlesOf(block)) {
        ASSERT_GE(particle.y, 0.1f - 1e-3f);
        ASSERT_LT(particle.y, 1.f) << "they fell";
    }
}

TEST_F(PhysicsSystemTest, ATiltedFloorHoldsThemOnItsSide) {
    // Turned by 30 degrees around Z: they slide down along it, but never through it.
    const auto floor{MakeFloor(Transform{glm::vec3{0.f}, glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 0.f, 1.f})})};
    const auto block{MakeLooseParticles({0.f, 2.f, 0.f})};
    const auto normal{Registry.get<RelativeTransform>(floor).Value.Rotation * glm::vec3{0.f, 1.f, 0.f}};
    for (int frame{0}; frame < 180; ++frame) {
        static_cast<void>(Frame(1));
        for (const auto particle : ParticlesOf(block)) {
            ASSERT_GE(glm::dot(normal, particle), 0.1f - 1e-3f) << "frame " << frame;
        }
    }
    EXPECT_LT(ParticlesOf(block)[0].x, -0.5f) << "they slid down";
}

TEST_F(PhysicsSystemTest, ARopeLiesOnTheFloorWithItsThickness) {
    MakeFloor(Transform{{0.f, -1.f, 0.f}});
    // Hanging 0.5 m above the floor, 2 m long: it falls and swings onto the floor.
    const auto rope{MakeRope({0.f, -0.5f, 0.f}, {.Length = 2.f, .Segments = 10, .Mass = 1.f, .Radius = 0.05f})};
    Run(240);
    auto lowest{1.f};
    for (const auto particle : ParticlesOf(rope)) {
        ASSERT_GE(particle.y, -1.f + 0.05f - 1e-3f);
        lowest = std::min(lowest, particle.y);
    }
    EXPECT_NEAR(lowest, -1.f + 0.05f, 0.01f) << "it lies on the floor";
}

TEST_F(PhysicsSystemTest, AFloorFollowsItsEntity) {
    const auto floor{MakeFloor()};
    const auto block{MakeLooseParticles({0.f, 1.f, 0.f}, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f})};
    Run(60);
    TransformUtils::SetRelativeTransform(Registry, floor, Transform{{0.f, 0.5f, 0.f}});
    Run(1);
    EXPECT_GE(ParticlesOf(block)[0].y, 0.6f - 1e-3f);
}

TEST_F(PhysicsSystemTest, AFloorThatRisesThrowsWhatLiesOnIt) {
    const auto floor{MakeFloor()};
    const auto ball{MakeLooseParticles({0.f, 0.1f, 0.f}, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f})};
    Run(30);
    // 3 m/s: 5 cm in each frame.
    auto height{0.f};
    for (int frame{0}; frame < 12; ++frame) {
        height += 0.05f;
        TransformUtils::SetRelativeTransform(Registry, floor, Transform{{0.f, height, 0.f}});
        Run(1);
    }
    EXPECT_NEAR(ParticlesOf(ball)[0].y, height + 0.1f, 2e-3f);
    // The floor goes there during the step, and what lies on it goes as fast: put there at once, it would only take the ball out.
    EXPECT_NEAR(System.GetSolver().GetVelocities()[Registry.get<ParticleBody>(ball).Particles.First].y, 3.f, 0.05f);
}

TEST_F(PhysicsSystemTest, MovingTheOriginDoesNotThrowWhatLiesOnAFloor) {
    MakeFloor();
    const auto ball{MakeLooseParticles({0.f, 0.1f, 0.f}, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f})};
    Run(30);
    // The floor is 40 m further for the solver, and has not moved.
    Settings.Origin = {3.f, -40.f, 2.f};
    Run(30);
    EXPECT_VEC3_NEAR(ParticlesOf(ball)[0], glm::vec3(-3.f, 40.1f, -2.f), 1e-3f);
    EXPECT_NEAR(glm::length(System.GetSolver().GetVelocities()[Registry.get<ParticleBody>(ball).Particles.First]), 0.f, 1e-3f);
}

TEST_F(PhysicsSystemTest, CollidersThatComeAndGoLeaveTheOtherPlanesWhereTheyAre) {
    MakeFloor();
    const auto ball{MakeLooseParticles({0.f, 0.1f, 0.f}, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f})};
    Run(30);
    const auto atRest{[&] {
        EXPECT_NEAR(ParticlesOf(ball)[0].y, 0.1f, 1e-3f);
        EXPECT_NEAR(glm::length(System.GetSolver().GetVelocities()[Registry.get<ParticleBody>(ball).Particles.First]), 0.f, 1e-3f);
    }};
    // 5 m under the floor: were the plane of one taken for the plane of the other, it would come back up through the ball in a step.
    const auto other{MakeFloor(Transform{{0.f, -5.f, 0.f}})};
    Run(1);
    atRest();
    Registry.destroy(other);
    Run(1);
    atRest();
}

TEST_F(PhysicsSystemTest, AFloorThatAppearsOverAParticleTakesItOutWithoutThrowingIt) {
    MakeFloor();
    const auto ball{MakeLooseParticles({0.f, 0.1f, 0.f}, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f})};
    Run(30);
    MakeFloor(Transform{{0.f, 2.f, 0.f}});
    auto fastestUp{0.f};
    for (int frame{0}; frame < 30; ++frame) {
        Run(1);
        fastestUp = std::max(fastestUp, System.GetSolver().GetVelocities()[Registry.get<ParticleBody>(ball).Particles.First].y);
    }
    EXPECT_NEAR(ParticlesOf(ball)[0].y, 2.1f, 2e-3f);
    // 2 m in a step would be 120 m/s.
    EXPECT_LT(fastestUp, 1.f);
}

TEST_F(PhysicsSystemTest, TheFrictionComesFromTheSettings) {
    // A floor that leans by 20 degrees: what lies on it stays with the friction that the settings have unless they are told, and
    // slides down with none.
    MakeFloor(Transform{glm::vec3{0.f}, glm::angleAxis(glm::radians(-20.f), glm::vec3{0.f, 0.f, 1.f})});
    const auto block{MakeLooseParticles({0.f, 0.3f, 0.f}, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 0.1f})};
    EXPECT_EQ(System.GetSolver().GetSettings().Friction, 0.f);
    Run(60);
    EXPECT_EQ(System.GetSolver().GetSettings().Friction, 0.5f);
    const auto landed{ParticlesOf(block)[0]};
    Run(60);
    EXPECT_LT(glm::distance(ParticlesOf(block)[0], landed), 1e-3f);

    Settings.Friction = 0.f;
    Run(60);
    EXPECT_GT(glm::distance(ParticlesOf(block)[0], landed), 1.f);
}

TEST_F(PhysicsSystemTest, TheRestitutionComesFromTheSettings) {
    Settings.Restitution = 1.f;
    MakeFloor();
    const auto ball{MakeLooseParticles({0.f, 1.1f, 0.f}, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f})};
    auto highestAfterTheBounce{0.f};
    for (int frame{0}; frame < 120; ++frame) {
        static_cast<void>(Frame(1));
        if (System.GetSolver().GetVelocities()[Registry.get<ParticleBody>(ball).Particles.First].y > 0.f) {
            highestAfterTheBounce = std::max(highestAfterTheBounce, ParticlesOf(ball)[0].y);
        }
    }
    EXPECT_NEAR(highestAfterTheBounce, 1.1f, 0.05f) << "back where it fell from";
}

TEST_F(PhysicsSystemTest, WhatFallsOnASphereOrOnABoxLiesOnIt) {
    // A sphere of half a meter, and a box that is turned and twice as large as it says: 2 m wide and deep, 1 m high.
    MakeSphereCollider(Transform{{0.f, 0.f, 0.f}});
    MakeBoxCollider(Transform{{5.f, 0.f, 0.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f}), 2.f}, {0.5f, 0.25f, 0.5f});
    const auto onTheSphere{MakeBall({0.f, 1.f, 0.f})};
    const auto onTheBox{MakeBall({5.9f, 1.f, 0.9f})};
    const auto besideTheBox{MakeBall({6.2f, 1.f, 0.f})};
    Run(120);
    EXPECT_VEC3_NEAR(ParticlesOf(onTheSphere)[0], glm::vec3(0.f, 0.6f, 0.f), 1e-3f);
    EXPECT_VEC3_NEAR(ParticlesOf(onTheBox)[0], glm::vec3(5.9f, 0.6f, 0.9f), 1e-3f);
    EXPECT_LT(ParticlesOf(besideTheBox)[0].y, -5.f) << "past it";
}

TEST_F(PhysicsSystemTest, WhatFallsOnACapsuleLiesOnIt) {
    // Lying along X, and twice as large as it says: half a meter thick around an axis of 2 m.
    const auto capsule{Registry.create()};
    TransformUtils::AddTransform(Registry, capsule, Transform{{0.f, 0.f, 0.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f}), 2.f});
    PhysicsFactory::AddCapsuleCollider(Registry, capsule, {.Radius = 0.25f, .HalfHeight = 0.5f});
    // Over its middle, over the end of its axis, and beyond its round end.
    const auto onIt{MakeBall({0.7f, 1.f, 0.f})};
    const auto onItsEnd{MakeBall({-1.f, 1.f, 0.f})};
    const auto past{MakeBall({1.7f, 1.f, 0.f})};
    Run(120);
    EXPECT_VEC3_NEAR(ParticlesOf(onIt)[0], glm::vec3(0.7f, 0.6f, 0.f), 1e-3f);
    EXPECT_VEC3_NEAR(ParticlesOf(onItsEnd)[0], glm::vec3(-1.f, 0.6f, 0.f), 1e-3f);
    EXPECT_LT(ParticlesOf(past)[0].y, -5.f) << "past it";
}

TEST_F(PhysicsSystemTest, TheLinesOfACapsuleAreOnIt) {
    const Transform placed{{3.f, 1.f, -2.f}, glm::angleAxis(glm::radians(40.f), glm::normalize(glm::vec3{1.f, 0.f, 1.f})), 2.f};
    const auto capsule{Registry.create()};
    TransformUtils::AddTransform(Registry, capsule, placed);
    PhysicsFactory::AddCapsuleCollider(Registry, capsule, {.Radius = 0.25f, .HalfHeight = 0.5f});
    const auto& lines{Frame(1)};
    // A circle at each end of its axis, two half circles over each end, and four lines along it.
    ASSERT_EQ(lines.size(), 2u * (24u + 2u * 12u) + 4u);
    const Solid solid{.Shape = SolidCapsule{.Radius = 0.5f, .HalfHeight = 1.f}, .Position = placed.Position, .Rotation = placed.Rotation};
    for (const auto& line : lines) {
        ASSERT_NEAR(FindSurfaceDistance(solid, line.Start).Distance, 0.f, 1e-4f);
        ASSERT_NEAR(FindSurfaceDistance(solid, line.End).Distance, 0.f, 1e-4f);
    }
    // All of it: as far as its ends, and around it.
    auto highest{-1.f};
    auto lowest{1.f};
    const auto axis{placed.Rotation * glm::vec3{0.f, 1.f, 0.f}};
    for (const auto& line : lines) {
        highest = std::max(highest, glm::dot(line.Start - placed.Position, axis));
        lowest = std::min(lowest, glm::dot(line.Start - placed.Position, axis));
    }
    EXPECT_NEAR(highest, 1.5f, 1e-4f);
    EXPECT_NEAR(lowest, -1.5f, 1e-4f);
}

TEST_F(PhysicsSystemTest, AScaledSphereIsAsLargeAsItsEntityMakesIt) {
    MakeSphereCollider(Transform{{0.f, 0.f, 0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 3.f}, 0.5f);
    const auto ball{MakeBall({0.f, 3.f, 0.f})};
    Run(120);
    EXPECT_NEAR(ParticlesOf(ball)[0].y, 1.6f, 1e-3f);
}

TEST_F(PhysicsSystemTest, TheCollidersHaveTheNonUniformScaleOfTheirEntities) {
    constexpr glm::quat straight{0.f, 0.f, 0.f, 1.f};
    // 4 m wide, 1 m high and 1 m deep.
    MakeBoxCollider(Transform{{0.f, 0.f, 0.f}, straight, {4.f, 1.f, 1.f}}, {0.5f, 0.5f, 0.5f});
    // A sphere stays one: as large as its longest side.
    MakeSphereCollider(Transform{{10.f, 0.f, 0.f}, straight, {1.f, 0.5f, 2.f}}, 0.5f);
    // 4 m tall in all, 1 m thick: its ends stay round.
    const auto capsule{Registry.create()};
    TransformUtils::AddTransform(Registry, capsule, Transform{{20.f, 0.f, 0.f}, straight, {2.f, 4.f, 1.f}});
    PhysicsFactory::AddCapsuleCollider(Registry, capsule, {.Radius = 0.25f, .HalfHeight = 0.25f});
    const auto atTheEndOfTheBox{MakeBall({1.9f, 1.f, 0.f})};
    const auto besideTheBox{MakeBall({0.f, 1.f, 0.7f})};
    const auto onTheSphere{MakeBall({10.f, 2.f, 0.f})};
    const auto onTheCapsule{MakeBall({20.f, 3.f, 0.f})};
    Run(120);
    EXPECT_VEC3_NEAR(ParticlesOf(atTheEndOfTheBox)[0], glm::vec3(1.9f, 0.6f, 0.f), 1e-3f);
    EXPECT_LT(ParticlesOf(besideTheBox)[0].y, -5.f) << "past it";
    EXPECT_NEAR(ParticlesOf(onTheSphere)[0].y, 1.1f, 1e-3f);
    EXPECT_NEAR(ParticlesOf(onTheCapsule)[0].y, 2.1f, 1e-3f);
}

TEST_F(PhysicsSystemTest, ABoxThatMovesCarriesWhatLiesOnIt) {
    const auto box{MakeBoxCollider(Transform{{0.f, -0.5f, 0.f}}, {1.f, 0.5f, 1.f})};
    const auto ball{MakeBall({0.f, 0.1f, 0.f})};
    Run(30);
    // 3 m/s up and 1 m/s sideways: 5 cm and 1.7 cm in each frame.
    glm::vec3 position{0.f, -0.5f, 0.f};
    for (int frame{0}; frame < 30; ++frame) {
        position += glm::vec3{1.f, 3.f, 0.f} * Step;
        TransformUtils::SetRelativeTransform(Registry, box, Transform{position});
        Run(1);
    }
    EXPECT_NEAR(ParticlesOf(ball)[0].y, position.y + 0.6f, 2e-3f);
    // It goes there during the steps, and what lies on it goes as fast, held by the friction of the settings.
    EXPECT_NEAR(VelocityOf(ball).y, 3.f, 0.05f);
    EXPECT_NEAR(VelocityOf(ball).x, 1.f, 0.05f);
    EXPECT_GT(ParticlesOf(ball)[0].x, 0.3f);
}

TEST_F(PhysicsSystemTest, MovingTheOriginDoesNotThrowWhatLiesOnABox) {
    MakeBoxCollider(Transform{{0.f, -0.5f, 0.f}}, {1.f, 0.5f, 1.f});
    const auto ball{MakeBall({0.f, 0.1f, 0.f})};
    Run(30);
    Settings.Origin = {100.f, -50.f, 20.f};
    Run(30);
    // In the space of the solver, which is now elsewhere.
    EXPECT_VEC3_NEAR(ParticlesOf(ball)[0] + Settings.Origin, glm::vec3(0.f, 0.1f, 0.f), 1e-3f);
    EXPECT_NEAR(glm::length(VelocityOf(ball)), 0.f, 1e-2f);
}

TEST_F(PhysicsSystemTest, CollidersThatComeAndGoLeaveTheOtherSolidsWhereTheyAre) {
    // An entity with a collider of each kind: a box with its top at height 0, and a sphere around the same center that comes
    // out of it by 70 cm. A ball on the sphere, and one on a corner of the box.
    const auto both{MakeBoxCollider(Transform{{0.f, -0.5f, 0.f}}, {1.f, 0.5f, 1.f})};
    PhysicsFactory::AddSphereCollider(Registry, both, {.Radius = 1.2f});
    const auto ball{MakeBall({0.f, 0.8f, 0.f})};
    const auto onTheBox{MakeBall({0.9f, 0.1f, 0.9f})};
    Run(30);
    const auto atRest{[&] {
        EXPECT_NEAR(ParticlesOf(ball)[0].y, 0.8f, 1e-3f);
        EXPECT_NEAR(ParticlesOf(onTheBox)[0].y, 0.1f, 1e-3f);
        EXPECT_NEAR(glm::length(VelocityOf(ball)), 0.f, 1e-2f);
        EXPECT_NEAR(glm::length(VelocityOf(onTheBox)), 0.f, 1e-2f);
    }};
    // Far under them: were the solid of one taken for the solid of another, it would come through the balls in a step.
    const auto sphere{MakeSphereCollider(Transform{{0.f, -30.f, 0.f}})};
    const auto box{MakeBoxCollider(Transform{{0.f, -40.f, 0.f}})};
    Run(1);
    atRest();
    Registry.destroy(sphere);
    Run(1);
    atRest();
    Registry.destroy(box);
    Run(1);
    atRest();

    // Without its sphere, the ball that lay on it falls onto the box.
    Registry.remove<SphereCollider>(both);
    Run(60);
    EXPECT_NEAR(ParticlesOf(ball)[0].y, 0.1f, 1e-3f);
    EXPECT_NEAR(ParticlesOf(onTheBox)[0].y, 0.1f, 1e-3f);
}

TEST_F(PhysicsSystemTest, TheDebugLinesShowTheSolids) {
    // Where they are in the world, wherever the origin of the solver is.
    Settings.Origin = {100.f, -50.f, 20.f};
    MakeSphereCollider(Transform{{0.f, 0.f, 0.f}}, 2.f);
    MakeBoxCollider(Transform{{10.f, 0.f, 0.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f})}, {1.f, 2.f, 3.f});
    const auto& lines{Frame(0)};
    // Three circles of 24 sides around the sphere, the 12 edges of the box.
    ASSERT_EQ(lines.size(), 3u * 24u + 12u);
    for (auto line{0uz}; line < 72; ++line) {
        ASSERT_NEAR(glm::length(lines[line].Start), 2.f, 1e-5f) << "line " << line;
        ASSERT_NEAR(glm::length(lines[line].End), 2.f, 1e-5f) << "line " << line;
    }
    // Turned by a quarter around Z: 4 m wide, 2 high, 6 deep.
    Box bounds{std::span<const glm::vec3>{}};
    for (auto line{72uz}; line < lines.size(); ++line) {
        for (const auto point : {lines[line].Start, lines[line].End}) {
            bounds.Min = glm::min(bounds.Min, point);
            bounds.Max = glm::max(bounds.Max, point);
        }
    }
    EXPECT_VEC3_NEAR(bounds.Min, glm::vec3(8.f, -1.f, -3.f), 1e-5f);
    EXPECT_VEC3_NEAR(bounds.Max, glm::vec3(12.f, 1.f, 3.f), 1e-5f);
}

TEST_F(PhysicsSystemTest, TheDebugLinesShowTheParticlesAndTheFloors) {
    MakeFloor();
    MakeLooseParticles({0.f, 2.f, 0.f}, {.Counts = {2, 1, 1}, .Radius = 0.1f, .Mass = 1.f});
    // A cross for each particle, an 11 x 11 grid for the floor.
    EXPECT_EQ(Frame(0).size(), 2u * 3u + 22u);
}

// ---------------------------------------------------------------------------------------------------------------------
// The particles of the objects, for who draws them
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(PhysicsSystemTest, TheDrawnParticlesAreWhereTheOnesOfEachObjectAre) {
    auto& drawn{Registry.ctx().emplace<DrawnParticles>()};
    const auto rope{MakeRope(glm::vec3{0.f})};
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, {.Size = {2.f, 1.f}, .Segments = {4, 2}, .Radius = 0.f})};
    const auto loose{MakeLooseParticles({5.f, 3.f, 0.f}, {.Counts = {2, 3, 4}})};
    // At the end of the step: where the particles are now.
    static_cast<void>(Frame(1, 1.f));

    // One after the other.
    ASSERT_EQ(drawn.Objects.size(), 3u);
    for (const auto entity : {rope, cloth, loose}) {
        EXPECT_EQ(std::ranges::count(drawn.Objects, entity, &DrawnParticles::Object::Entity), 1);
    }
    uint32_t next{0};
    for (const auto& [entity, first, count] : drawn.Objects) {
        const auto particles{ParticlesOf(entity)};
        EXPECT_EQ(first, next);
        ASSERT_EQ(count, particles.size());
        for (uint32_t i{0}; i < count; ++i) {
            EXPECT_EQ(drawn.Positions[first + i], particles[i]);
        }
        next += count;
    }
    EXPECT_EQ(drawn.Positions.size(), ParticlesOf(rope).size() + 5u * 3u + 2u * 3u * 4u);
}

TEST_F(PhysicsSystemTest, TheDrawnParticlesAreBetweenTheLastTwoSteps) {
    auto& drawn{Registry.ctx().emplace<DrawnParticles>()};
    auto loose{SmallCloth};
    loose.Pins = ClothPins::None;
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, loose)};
    static_cast<void>(Frame(1));
    const auto before{ParticlesOf(cloth).front()};
    static_cast<void>(Frame(1, 0.25f));
    const auto after{ParticlesOf(cloth).front()};
    ASSERT_LT(after.y, before.y);
    EXPECT_VEC3_NEAR(drawn.Positions.front(), glm::mix(before, after, 0.25f), 1e-6f);
}

TEST_F(PhysicsSystemTest, TheDrawnParticlesAreWrittenFromScratch) {
    auto& drawn{Registry.ctx().emplace<DrawnParticles>()};
    const auto cloth{MakeCloth(Transform{}, SmallCloth)};
    static_cast<void>(Frame(1));
    static_cast<void>(Frame(1));
    EXPECT_EQ(drawn.Objects.size(), 1u);
    EXPECT_EQ(drawn.Positions.size(), SmallClothColumns * SmallClothColumns);
    // Also in a frame without steps.
    static_cast<void>(Frame(0));
    EXPECT_EQ(drawn.Objects.size(), 1u);

    Registry.destroy(cloth);
    static_cast<void>(Frame(0));
    EXPECT_TRUE(drawn.Objects.empty());
    EXPECT_TRUE(drawn.Positions.empty());
}

TEST_F(PhysicsSystemTest, WithoutTheResourceTheObjectsAreSimulatedAnyway) {
    const auto cloth{MakeCloth(Transform{}, SmallCloth)};
    Run(3);
    EXPECT_TRUE(Registry.all_of<ParticleBody>(cloth));
}
