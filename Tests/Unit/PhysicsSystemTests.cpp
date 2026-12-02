// The physics in the scene: the ropes are made, simulated in the fixed steps, drawn between two steps, and freed with their entities.

#include "Support/GlmTesting.h"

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

#include <vector>

namespace {

constexpr float Step{1.f / 60.f};

class PhysicsSystemTest : public testing::Test {
protected:
    entt::entity MakeRope(const glm::vec3 position, const Rope& rope = {.Length = 2.f, .Segments = 4, .Mass = 1.f}) {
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

    entt::registry Registry{};
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>(PhysicsSettings{.DrawConstraints = true})};
    DebugLines& Debug{Registry.ctx().emplace<DebugLines>()};
    PhysicsSystem System{Registry};
};

}

TEST_F(PhysicsSystemTest, ARopeIsMadeWhereItsEntityIs) {
    // Not yet updated by TransformSystem: the WorldTransform of the entity is still the default one.
    const auto rope{Registry.create()};
    TransformUtils::AddTransform(Registry, rope, Transform{{1.f, 2.f, 3.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f})});
    PhysicsFactory::AddRope(Registry, rope, {.Length = 2.f, .Segments = 4, .Mass = 1.f});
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
    Settings.DrawConstraints = false;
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
