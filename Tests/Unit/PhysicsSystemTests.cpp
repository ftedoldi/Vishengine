// The physics in the scene: the ropes are made, simulated in the fixed steps, drawn between two steps, and freed with their entities.

#include "Support/GlmTesting.h"

#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/ParticleBody.h"
#include "Components/Physics/Rope.h"
#include "Core/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Resources/DebugLines.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsSettings.h"
#include "Systems/PhysicsSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <algorithm>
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

    // A frame with these steps; returns the lines drawn in it.
    const std::vector<DebugLines::Line>& Frame(const uint32_t steps = 1, const float alpha = 0.f) {
        Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = Step, .FixedSteps = steps, .FixedStepSeconds = Step, .FixedStepAlpha = alpha});
        Lines().clear();
        System.Update(Registry);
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

    entt::entity MakeLooseParticles(const glm::vec3 position, const LooseParticles& particles = {.Counts = {3, 3, 3}, .Radius = 0.1f, .Mass = 0.1f}) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, Transform{position});
        PhysicsFactory::AddLooseParticles(Registry, entity, particles);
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
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>(PhysicsSettings{.DrawDebugLines = true})};
    DebugLines& Debug{Registry.ctx().emplace<DebugLines>()};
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
    Settings.DrawDebugLines = false;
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
    EXPECT_EQ(System.GetSolver().GetContactPairCount(), 0u) << "made apart from each other";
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

TEST_F(PhysicsSystemTest, TheDebugLinesShowTheParticlesAndTheFloors) {
    MakeFloor();
    MakeLooseParticles({0.f, 2.f, 0.f}, {.Counts = {2, 1, 1}, .Radius = 0.1f, .Mass = 1.f});
    // A cross for each particle, an 11 x 11 grid for the floor.
    EXPECT_EQ(Frame(0).size(), 2u * 3u + 22u);
}
