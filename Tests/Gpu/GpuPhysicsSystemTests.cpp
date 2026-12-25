// The physics effects in the scene: they are simulated on the GPU, and drawn as the objects of the same scene that are not effects,
// which are on the CPU and are tested against the physics (PhysicsSystemTests). Not what several particles
// do when they touch each other, which the two solvers do in different ways: see GpuParticleSolver.

#include "Coordinates/Transform.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleRange.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"

#include "Components/Physics/Cloth.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/ParticleBody.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Paths.h"
#include "Resources/DrawnParticles.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Resources/FrameTime.h"
#include "Debug/Draw/ParticleLines.h"
#include "Debug/Systems/PhysicsDebugSystem.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/PhysicsState.h"
#include "Systems/PhysicsEffectsSystem.h"
#include "Systems/PhysicsSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <format>
#include <memory>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace {

constexpr float Step{1.f / 60.f};

// 1 m wide and long, 81 particles, 12.5 cm from each other. It goes through itself: kept out, its particles touch each other,
// which the two solvers do in different ways.
constexpr Cloth SmallCloth{.Size = {1.f, 1.f}, .Segments = {8, 8}, .Mass = 0.5f, .Radius = 0.f, .CollidesWithItself = false};

// The same, with nothing that holds it and a thickness: it falls, and the floors stop it.
constexpr Cloth LooseCloth{.Size = {1.f, 1.f}, .Segments = {8, 8}, .Mass = 0.5f, .Pins = ClothPins::None, .Radius = 0.02f, .CollidesWithItself = false};

// How far the GPU may be from the CPU. The two round differently, and the motion makes what differs grow: measured on two hanging
// cloths, 1.5e-6 m after 10 steps, 3e-6 after 30, 1e-4 after 60. So the scenes are compared for a short time, in which the largest
// difference measured in these tests is 2.7e-5 m (40 m from the origin), and 0 for what falls flat and lies on a floor.
constexpr float Near{1e-4f};

// A scene, and the systems that simulate it.
struct World {
    entt::registry Registry{};
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>()};
    DebugShowFlags& ShowFlags{Registry.ctx().emplace<DebugShowFlags>(DebugShowFlags{.PhysicsLines = true})};
    DebugLines& Debug{Registry.ctx().emplace<DebugLines>()};
    ParticleLines& Lines{Registry.ctx().emplace<ParticleLines>()};
    DrawnParticles& Drawn{Registry.ctx().emplace<DrawnParticles>()};
    PhysicsState& State{Registry.ctx().emplace<PhysicsState>()};
    PhysicsColliders& Colliders{Registry.ctx().emplace<PhysicsColliders>()};
    PhysicsEffectsState& EffectsState{Registry.ctx().emplace<PhysicsEffectsState>()};

    // After the registry they are connected to: destroyed before.
    std::unique_ptr<PhysicsSystem> System{};

    // Null in the scene without effects.
    std::unique_ptr<PhysicsEffectsSystem> Effects{};
};

class GpuPhysicsSystemTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        GpuSolver = std::make_unique<GpuParticleSolver>(Device(), Paths::GetSpirvDirectory());
        Gpu.System = std::make_unique<PhysicsSystem>(Gpu.Registry);
        Gpu.Effects = std::make_unique<PhysicsEffectsSystem>(Gpu.Registry, *GpuSolver);
        Cpu.System = std::make_unique<PhysicsSystem>(Cpu.Registry);
    }

    // The same entity in the two scenes: made in the same order, they have the same name.
    template<typename Make>
    entt::entity InBoth(const Make& make) {
        const auto entity{make(Gpu.Registry)};
        EXPECT_EQ(make(Cpu.Registry), entity);
        return entity;
    }

    // The same object in the two scenes, which is an effect in the one on the GPU.
    template<typename Make>
    entt::entity InBothAsEffect(const Make& make) {
        const auto entity{InBoth(make)};
        Gpu.Registry.emplace<PhysicsEffectTag>(entity);
        return entity;
    }

    entt::entity MakeRope(const glm::vec3 position, const Rope& rope = {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.f}) {
        return InBothAsEffect([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, Transform{position});
            PhysicsFactory::AddRope(registry, entity, rope);
            return entity;
        });
    }

    entt::entity MakeCloth(const Transform& transform, const Cloth& cloth) {
        return InBothAsEffect([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, transform);
            PhysicsFactory::AddCloth(registry, entity, cloth);
            return entity;
        });
    }

    entt::entity MakeLooseParticles(const glm::vec3 position, const LooseParticles& particles = {.Counts = {3, 3, 3}, .Radius = 0.1f, .Mass = 0.1f}) {
        return InBothAsEffect([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, Transform{position});
            PhysicsFactory::AddLooseParticles(registry, entity, particles);
            return entity;
        });
    }

    entt::entity MakeBoxCollider(const Transform& transform, const glm::vec3 halfSize) {
        return InBoth([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, transform);
            PhysicsFactory::AddBoxCollider(registry, entity, {.HalfExtents = halfSize});
            return entity;
        });
    }

    entt::entity MakeSphereCollider(const Transform& transform, const float radius) {
        return InBoth([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, transform);
            PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = radius});
            return entity;
        });
    }

    entt::entity MakeFloor(const Transform& transform = Transform{}) {
        return InBoth([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, transform);
            PhysicsFactory::AddPlaneCollider(registry, entity);
            return entity;
        });
    }

    void Move(const entt::entity entity, const Transform& transform) {
        for (auto* const world : {&Gpu, &Cpu}) {
            TransformUtils::SetRelativeTransform(world->Registry, entity, transform);
        }
    }

    void Destroy(const entt::entity entity) {
        for (auto* const world : {&Gpu, &Cpu}) {
            world->Registry.destroy(entity);
        }
    }

    template<typename Change>
    void ChangeSettings(const Change& change) {
        for (auto* const world : {&Gpu, &Cpu}) {
            change(world->Settings);
        }
    }

    void ShowPhysicsLines(const bool areShown) {
        for (auto* const world : {&Gpu, &Cpu}) {
            world->ShowFlags.PhysicsLines = areShown;
        }
    }

    // A frame of the two scenes with these steps. alpha: how far from the step before the last to the last one they are drawn.
    void Frame(const uint32_t steps = 1, const float alpha = 1.f) {
        for (auto* const world : {&Gpu, &Cpu}) {
            world->Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = Step, .FixedSteps = steps, .FixedStepSeconds = Step, .FixedStepAlpha = alpha});
            world->Debug.Lines.clear();
            world->System->Update(world->Registry);
            if (world->Effects) {
                world->Effects->Update(world->Registry);
            }
            PhysicsDebugSystem::Update(world->Registry);
        }
    }

    void Run(const int frames) {
        for (int i{0}; i < frames; ++i) {
            Frame();
        }
    }

    // The lines of the scene on the GPU. The ones of its particles are drawn there, from its buffers (see ParticleLines): they
    // are read from those here, object after object as the system writes the ones of the particles that are on the CPU. Then the
    // ones the system writes itself, of the planes and of the solids.
    std::vector<DebugLines::Line> GpuLines() {
        std::vector<DebugLines::Line> lines{};
        const auto& drawn{Gpu.Lines};
        if (drawn.ParticleCount > 0) {
            std::vector<glm::vec4> now(drawn.ParticleCount);
            std::vector<glm::vec4> before(drawn.ParticleCount);
            std::vector<glm::vec4> radii(drawn.ParticleCount);
            auto& commands{Device().GetCommands()};
            commands.Read(*drawn.PositionBuffer, 0, std::as_writable_bytes(std::span{now}));
            commands.Read(*drawn.PreviousPositionBuffer, 0, std::as_writable_bytes(std::span{before}));
            commands.Read(*drawn.RadiusBuffer, 0, std::as_writable_bytes(std::span{radii}));
            std::vector<DistanceConstraint> constraints(drawn.ConstraintCount);
            if (drawn.ConstraintCount > 0) {
                commands.Read(*drawn.ConstraintBuffer, 0, std::as_writable_bytes(std::span{constraints}));
            }
            const auto drawnAt{[&](const uint32_t particle) { return glm::mix(glm::vec3{before[particle]}, glm::vec3{now[particle]}, drawn.Alpha) + drawn.Origin; }};
            Gpu.Registry.view<const EffectBody>().each([&](const EffectBody& body) {
                for (auto i{body.Constraints.First}; i < body.Constraints.First + body.Constraints.Count; ++i) {
                    lines.push_back({drawnAt(constraints[i].First), drawnAt(constraints[i].Second), drawn.ConstraintColor, 0.f});
                }
                for (auto i{body.Particles.First}; i < body.Particles.First + body.Particles.Count; ++i) {
                    if (const auto radius{radii[i].w}; radius > 0.f) {
                        for (const auto axis : {glm::vec3{1.f, 0.f, 0.f}, glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, 0.f, 1.f}}) {
                            lines.push_back({drawnAt(i) - axis * radius, drawnAt(i) + axis * radius, drawn.ParticleColor, 0.f});
                        }
                    }
                }
            });
        }
        lines.append_range(Gpu.Debug.Lines);
        return lines;
    }

    // How far the line of the scene on the GPU that is the furthest from the one of the scene on the CPU is from it.
    float LargestLineDifference() {
        const auto lines{GpuLines()};
        const auto& expected{Cpu.Debug.Lines};
        EXPECT_FALSE(expected.empty());
        EXPECT_EQ(lines.size(), expected.size());
        auto largest{0.f};
        for (auto i{0uz}; i < std::min(lines.size(), expected.size()); ++i) {
            for (const auto difference : {glm::distance(lines[i].Start, expected[i].Start), glm::distance(lines[i].End, expected[i].End)}) {
                // Not a number: larger than anything.
                largest = difference <= largest ? largest : difference;
            }
        }
        return largest;
    }

    // The cloths of the scene on the GPU, and which particles of its buffers are theirs.
    std::vector<DrawnParticles::Object> EffectCloths() {
        std::vector<DrawnParticles::Object> cloths{};
        for (const auto [entity, body] : Gpu.Registry.view<const EffectBody>().each()) {
            if (Gpu.Registry.all_of<Cloth>(entity)) {
                cloths.push_back({.Entity = entity, .First = body.Particles.First, .Count = body.Particles.Count});
            }
        }
        return cloths;
    }

    // The cloths of the scene on the CPU as they are drawn, without what else it has.
    DrawnParticles CpuCloths() {
        DrawnParticles cloths{};
        for (const auto& [entity, first, count] : Cpu.Drawn.Objects) {
            if (Cpu.Registry.all_of<Cloth>(entity)) {
                cloths.Objects.push_back({.Entity = entity, .First = static_cast<uint32_t>(cloths.Positions.size()), .Count = count});
                cloths.Positions.append_range(std::span{Cpu.Drawn.Positions}.subspan(first, count));
            }
        }
        return cloths;
    }

    // Where the particles of these cloths are drawn, one cloth after the other: read from the buffers that PhysicsEffectsState names.
    std::vector<glm::vec3> DrawnClothParticles() {
        const auto& state{Gpu.EffectsState};
        std::vector<glm::vec3> positions{};
        for (const auto& [_, first, count] : EffectCloths()) {
            std::vector<glm::vec4> now(count);
            std::vector<glm::vec4> before(count);
            const auto offset{first * sizeof(glm::vec4)};
            Device().GetCommands().Read(*state.PositionBuffer, offset, std::as_writable_bytes(std::span{now}));
            Device().GetCommands().Read(*state.PreviousPositionBuffer, offset, std::as_writable_bytes(std::span{before}));
            for (uint32_t i{0}; i < count; ++i) {
                positions.push_back(glm::mix(glm::vec3{before[i]}, glm::vec3{now[i]}, state.Alpha) + state.Origin);
            }
        }
        return positions;
    }

    // The same as for the lines, of the particles of the cloths as they are drawn.
    float LargestShapeDifference() {
        const auto positions{DrawnClothParticles()};
        const auto cloths{EffectCloths()};
        const auto expected{CpuCloths()};
        EXPECT_FALSE(expected.Positions.empty());
        // The same cloths in the same order: all on the GPU in a scene, all on the CPU in the other.
        EXPECT_TRUE(Gpu.Drawn.Objects.empty());
        EXPECT_EQ(cloths.size(), expected.Objects.size());
        for (auto i{0uz}; i < std::min(cloths.size(), expected.Objects.size()); ++i) {
            EXPECT_EQ(cloths[i].Entity, expected.Objects[i].Entity);
            EXPECT_EQ(cloths[i].Count, expected.Objects[i].Count);
        }
        EXPECT_EQ(positions.size(), expected.Positions.size());
        auto largest{0.f};
        for (auto i{0uz}; i < std::min(positions.size(), expected.Positions.size()); ++i) {
            const auto difference{glm::distance(positions[i], expected.Positions[i])};
            largest = difference <= largest ? largest : difference;
        }
        return largest;
    }

    ParticleRange GpuRangeOf(const entt::entity entity) { return Gpu.Registry.get<EffectBody>(entity).Particles; }

    // Where the particles of an entity are in the solver on the GPU, now.
    std::span<const glm::vec3> GpuParticlesOf(const entt::entity entity) {
        const auto [first, count]{GpuRangeOf(entity)};
        return GpuSolver->ReadPositions().subspan(first, count);
    }

    // How fast the fastest particle of an entity goes up, on the GPU.
    float FastestUp(const entt::entity entity) {
        const auto [first, count]{GpuRangeOf(entity)};
        const auto velocities{GpuSolver->ReadVelocities()};
        auto fastest{velocities[first].y};
        for (auto i{first}; i < first + count; ++i) {
            fastest = std::max(fastest, velocities[i].y);
        }
        return fastest;
    }

    // Before the systems that add to it: destroyed after.
    std::unique_ptr<GpuParticleSolver> GpuSolver{};

    // The scene whose ropes and cloths are effects.
    World Gpu{};

    // The same scene, all on the CPU: what the other is compared with.
    World Cpu{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// Who simulates what
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, TheEffectsAreOnTheGpu) {
    const auto rope{MakeRope({0.f, 0.f, 0.f})};
    const auto cloth{MakeCloth(Transform{{5.f, 0.f, 0.f}}, SmallCloth)};
    const auto block{MakeLooseParticles({10.f, 0.f, 0.f})};
    Frame(0);

    for (const auto entity : {rope, cloth, block}) {
        ASSERT_TRUE(Gpu.Registry.all_of<EffectBody>(entity));
        EXPECT_FALSE(Gpu.Registry.all_of<ParticleBody>(entity));
    }
    // One after the other in the same solver: what is in two does not touch.
    EXPECT_EQ(GpuRangeOf(rope).First, 0u);
    EXPECT_EQ(GpuRangeOf(cloth).First, 5u);
    EXPECT_EQ(GpuRangeOf(block).First, 5u + 81u);
    EXPECT_VEC3_NEAR(GpuSolver->ReadPositions()[5 + 4], glm::vec3(5.f, 0.f, 0.f), 1e-6f);
    EXPECT_VEC3_NEAR(GpuSolver->ReadPositions()[5 + 81 + 13], glm::vec3(10.f, 0.f, 0.f), 1e-6f);
    EXPECT_EQ(Gpu.System->GetSolver().GetParticleCount(), 0u) << "nothing on the CPU";

    // The same objects that are not effects are on the CPU.
    for (const auto entity : {rope, cloth, block}) {
        ASSERT_TRUE(Cpu.Registry.all_of<ParticleBody>(entity));
        EXPECT_FALSE(Cpu.Registry.all_of<EffectBody>(entity));
    }
    EXPECT_EQ(Cpu.Registry.get<ParticleBody>(block).Particles.First, 5u + 81u);
}

TEST_F(GpuPhysicsSystemTest, WhatIsNotAnEffectIsOnTheCpuNextToTheEffects) {
    auto& registry{Gpu.Registry};
    const auto onCpu{registry.create()};
    TransformUtils::AddTransform(registry, onCpu, Transform{{0.f, 0.f, 0.f}});
    PhysicsFactory::AddCloth(registry, onCpu, SmallCloth);
    const auto onGpu{registry.create()};
    TransformUtils::AddTransform(registry, onGpu, Transform{{5.f, 0.f, 0.f}});
    PhysicsFactory::AddCloth(registry, onGpu, SmallCloth);
    registry.emplace<PhysicsEffectTag>(onGpu);
    Frame(0);

    ASSERT_TRUE(registry.all_of<ParticleBody>(onCpu));
    ASSERT_TRUE(registry.all_of<EffectBody>(onGpu));
    EXPECT_FALSE(registry.all_of<EffectBody>(onCpu));
    EXPECT_FALSE(registry.all_of<ParticleBody>(onGpu));
    // Each the first one of its solver.
    EXPECT_EQ(registry.get<ParticleBody>(onCpu).Particles.First, 0u);
    EXPECT_EQ(GpuRangeOf(onGpu).First, 0u);
    EXPECT_EQ(Gpu.System->GetSolver().GetParticleCount(), 81u);
    EXPECT_EQ(GpuSolver->GetParticleCount(), 81u);
    // Both are drawn: the one on the CPU from its positions, the one on the GPU from its buffers.
    ASSERT_EQ(Gpu.Drawn.Objects.size(), 1u);
    EXPECT_EQ(Gpu.Drawn.Objects[0].Entity, onCpu);
    ASSERT_EQ(EffectCloths().size(), 1u);
    EXPECT_EQ(EffectCloths()[0].Entity, onGpu);
}

TEST_F(GpuPhysicsSystemTest, AnObjectThatBecomesAnEffectIsMadeAgainOnTheGpuAndBack) {
    auto& registry{Gpu.Registry};
    const auto cloth{registry.create()};
    TransformUtils::AddTransform(registry, cloth, Transform{{0.f, 3.f, 0.f}});
    PhysicsFactory::AddCloth(registry, cloth, SmallCloth);
    Run(10);
    ASSERT_TRUE(registry.all_of<ParticleBody>(cloth));
    EXPECT_EQ(Gpu.System->GetSolver().GetUsedParticleEnd(), 81u);

    registry.emplace<PhysicsEffectTag>(cloth);
    Frame(0);
    EXPECT_FALSE(registry.all_of<ParticleBody>(cloth));
    ASSERT_TRUE(registry.all_of<EffectBody>(cloth));
    EXPECT_EQ(Gpu.System->GetSolver().GetUsedParticleEnd(), 0u) << "its places on the CPU are free";
    // At rest where its entity is, as when it was made: the middle one of the last row, 1 m from the edge.
    EXPECT_VEC3_NEAR(GpuParticlesOf(cloth)[8 * 9 + 4], glm::vec3(0.f, 3.f, 1.f), 1e-6f);

    registry.remove<PhysicsEffectTag>(cloth);
    Frame(0);
    ASSERT_TRUE(registry.all_of<ParticleBody>(cloth));
    EXPECT_FALSE(registry.all_of<EffectBody>(cloth));
    EXPECT_EQ(Gpu.System->GetSolver().GetUsedParticleEnd(), 81u);
}

TEST_F(GpuPhysicsSystemTest, TheSettingsGoToTheSolverOnTheGpu) {
    ChangeSettings([](PhysicsSettings& settings) {
        settings.Gravity = {0.f, -1.6f, 0.f};
        settings.Substeps = 4;
        settings.Restitution = 0.5f;
        settings.Friction = 0.25f;
    });
    Frame(0);
    EXPECT_EQ(GpuSolver->GetSettings().Gravity, glm::vec3(0.f, -1.6f, 0.f));
    EXPECT_EQ(GpuSolver->GetSettings().Substeps, 4u);
    EXPECT_EQ(GpuSolver->GetSettings().Restitution, 0.5f);
    EXPECT_EQ(GpuSolver->GetSettings().Friction, 0.25f);
}

TEST_F(GpuPhysicsSystemTest, AStepWithAFastColliderHasTheSubstepsThatTheEffectsNeed) {
    // Kept out of itself, of particles 12.5 cm from each other: they go 2.5 cm in a substep at the most.
    auto kept{SmallCloth};
    kept.CollidesWithItself = true;
    MakeCloth(Transform{{0.f, 2.f, 0.f}}, kept);
    const auto box{MakeBoxCollider(Transform{{0.f, 1.f, -1.f}}, glm::vec3{0.5f})};
    Frame();
    EXPECT_EQ(GpuSolver->GetSettings().Substeps, 10u);

    // 48 cm in a step: 19.2 times that.
    Move(box, Transform{{0.f, 1.f, -0.52f}});
    Frame();
    EXPECT_EQ(GpuSolver->GetSettings().Substeps, 20u);
    EXPECT_EQ(Cpu.System->GetSolver().GetSettings().Substeps, 20u);
    // What the effects need costs nothing to the simulation of the same scene, which has nothing kept out of itself.
    EXPECT_EQ(Gpu.System->GetSolver().GetSettings().Substeps, 10u);

    Frame();
    EXPECT_EQ(GpuSolver->GetSettings().Substeps, 10u);
}

// ---------------------------------------------------------------------------------------------------------------------
// The motion, and what is drawn of it
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, ARopeSwingsAsOnTheCpu) {
    const auto rope{MakeRope({0.f, 0.f, 0.f}, {.Length = 2.f, .Segments = 8, .Mass = 1.f, .Radius = 0.f})};
    auto largest{0.f};
    auto lowest{0.f};
    for (int frame{0}; frame < 60; ++frame) {
        // Drawn a quarter of the way between the last two steps.
        Frame(1, 0.25f);
        ASSERT_EQ(GpuLines().size(), 8u);
        largest = std::max(largest, LargestLineDifference());
        lowest = std::min(lowest, GpuParticlesOf(rope).back().y);
    }
    EXPECT_LT(largest, Near);
    EXPECT_LT(lowest, -1.5f) << "it fell and swings";
}

TEST_F(GpuPhysicsSystemTest, ARopeHangsFromItsEntityWhereverItGoes) {
    const auto rope{MakeRope({0.f, 0.f, 0.f})};
    Frame();
    auto largest{0.f};
    // Dragged up by 5 m in a second.
    for (int i{1}; i <= 60; ++i) {
        const glm::vec3 position{0.f, 5.f * static_cast<float>(i) / 60.f, 0.f};
        Move(rope, Transform{position});
        Frame();
        EXPECT_VEC3_NEAR(GpuLines().front().Start, position, 1e-5f) << "frame " << i;
        largest = std::max(largest, LargestLineDifference());
    }
    Run(60);
    EXPECT_LT(std::max(largest, LargestLineDifference()), Near);
    EXPECT_LE(glm::distance(GpuParticlesOf(rope).back(), glm::vec3(0.f, 5.f, 0.f)), 2.01f) << "it hangs from there";
}

TEST_F(GpuPhysicsSystemTest, TheEffectsFollowTheirEntitiesAlsoAfterStepsWithoutSubsteps) {
    // Kept out of itself: it is teleported as a whole when its entity jumps.
    auto kept{SmallCloth};
    kept.CollidesWithItself = true;
    const auto cloth{MakeCloth(Transform{{3.f, 0.f, 0.f}}, kept)};
    const auto rope{MakeRope({0.f, 0.f, 0.f})};
    Frame();
    ChangeSettings([](PhysicsSettings& settings) { settings.Substeps = 0; });
    for (int frame{1}; frame <= 3; ++frame) {
        Move(rope, Transform{{0.f, 0.1f * static_cast<float>(frame), 0.f}});
        Move(cloth, Transform{{3.f, static_cast<float>(frame), 0.f}});
        Frame();
    }
    EXPECT_EQ(GpuParticlesOf(rope).front(), glm::vec3{0.f}) << "nothing moves";

    ChangeSettings([](PhysicsSettings& settings) { settings.Substeps = 10; });
    Frame();
    EXPECT_VEC3_NEAR(GpuParticlesOf(rope).front(), glm::vec3(0.f, 0.3f, 0.f), 1e-6f);
    EXPECT_VEC3_NEAR(GpuParticlesOf(cloth).front(), glm::vec3(2.5f, 3.f, 0.f), 1e-5f) << "its corner";
}

TEST_F(GpuPhysicsSystemTest, TheClothsAreDrawnAsOnTheCpu) {
    MakeRope({-5.f, 0.f, 0.f});
    const auto hanging{MakeCloth(Transform{{0.f, 3.f, 0.f}}, SmallCloth)};
    auto pinnedAlongItsEdge{SmallCloth};
    pinnedAlongItsEdge.Pins = ClothPins::Edge;
    MakeCloth(Transform{{5.f, 3.f, 0.f}, glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 1.f, 0.f})}, pinnedAlongItsEdge);

    auto largest{0.f};
    for (int frame{0}; frame < 30; ++frame) {
        Frame(1, 0.5f);
        ASSERT_EQ(EffectCloths().size(), 2u) << "only the cloths";
        largest = std::max(largest, LargestShapeDifference());
        largest = std::max(largest, LargestLineDifference());
    }
    EXPECT_LT(largest, Near);
    EXPECT_LT(GpuParticlesOf(hanging)[40].y, 3.f - 0.3f) << "it hangs from its corners";
}

TEST_F(GpuPhysicsSystemTest, WhatIsDrawnIsBetweenTheLastTwoStepsOfAFrameWithSeveral) {
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, LooseCloth)};
    Run(5);
    const auto before{GpuParticlesOf(cloth).front()};
    Frame(3, 0.25f);
    const auto after{GpuParticlesOf(cloth).front()};
    // Three steps further down, drawn within the last one.
    const auto drawn{DrawnClothParticles().front()};
    EXPECT_LT(drawn.y, glm::mix(before, after, 0.6f).y);
    EXPECT_GT(drawn.y, after.y);
    EXPECT_LT(LargestShapeDifference(), Near);
    EXPECT_LT(LargestLineDifference(), Near);
}

TEST_F(GpuPhysicsSystemTest, MovingTheOriginMovesNothingOfWhatIsDrawn) {
    MakeFloor(Transform{{0.f, -1.f, 0.f}});
    MakeRope({5.f, 0.f, 0.f}, {.Length = 2.f, .Segments = 10, .Mass = 1.f, .Radius = 0.05f});
    MakeCloth(Transform{{0.f, 3.f, 0.f}}, SmallCloth);
    Run(10);
    Frame(1, 0.5f);
    const auto lines{GpuLines()};
    const auto positions{DrawnClothParticles()};

    ChangeSettings([](PhysicsSettings& settings) { settings.Origin = {3.f, -40.f, 2.f}; });
    Frame(0, 0.5f);
    const auto linesAfterTheMove{GpuLines()};
    ASSERT_EQ(linesAfterTheMove.size(), lines.size());
    for (auto i{0uz}; i < lines.size(); ++i) {
        EXPECT_VEC3_NEAR(linesAfterTheMove[i].End, lines[i].End, 1e-5f) << "line " << i;
    }
    const auto afterTheMove{DrawnClothParticles()};
    ASSERT_EQ(afterTheMove.size(), positions.size());
    for (auto i{0uz}; i < positions.size(); ++i) {
        EXPECT_VEC3_NEAR(afterTheMove[i], positions[i], 1e-5f) << "particle " << i;
    }

    // And they go on as if nothing happened, 40 m further for the solvers.
    auto largest{0.f};
    for (int frame{0}; frame < 10; ++frame) {
        Frame(1, 0.5f);
        largest = std::max(largest, std::max(LargestLineDifference(), LargestShapeDifference()));
    }
    EXPECT_LT(largest, Near);
}

// ---------------------------------------------------------------------------------------------------------------------
// Objects that go
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, ADestroyedRopeGivesItsPlacesOnTheGpuToTheNextOne) {
    const auto first{MakeRope({0.f, 0.f, 0.f})};
    Frame();
    const auto places{GpuSolver->GetParticleCount()};
    const auto particles{GpuRangeOf(first)};
    Destroy(first);

    const auto second{MakeRope({10.f, 0.f, 0.f})};
    Frame();
    EXPECT_EQ(GpuRangeOf(second).First, particles.First);
    EXPECT_EQ(GpuSolver->GetParticleCount(), places);
    ASSERT_EQ(GpuLines().size(), 4u) << "only the lines of the new one";
    EXPECT_VEC3_NEAR(GpuLines().front().Start, glm::vec3(10.f, 0.f, 0.f), 1e-5f);
    EXPECT_LT(LargestLineDifference(), Near);
}

TEST_F(GpuPhysicsSystemTest, WhatIsDestroyedLeavesTheOthersWhereTheyAre) {
    MakeFloor(Transform{{0.f, -3.f, 0.f}});
    const auto rope{MakeRope({0.f, 0.f, 0.f})};
    const auto block{MakeLooseParticles({10.f, 0.f, 0.f})};
    Run(10);
    ASSERT_EQ(GpuRangeOf(block).First, 5u);

    Destroy(rope);
    Run(60);
    for (const auto particle : GpuParticlesOf(block)) {
        ASSERT_LT(particle.y, -2.f) << "the loose particles are still there, and fell";
        ASSERT_GE(particle.y, -3.f + 0.1f - 1e-3f);
    }

    // What comes next takes the places that are free, from the first: the cloths are made before the loose particles.
    Destroy(block);
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, SmallCloth)};
    const auto other{MakeLooseParticles({10.f, 0.f, 0.f})};
    Run(30);
    EXPECT_EQ(GpuRangeOf(cloth).First, 0u);
    EXPECT_EQ(GpuRangeOf(other).First, 81u);
    EXPECT_LT(LargestShapeDifference(), Near);
}

TEST_F(GpuPhysicsSystemTest, AClothKeptOutOfItselfGoesWithItsEntityThatJumpsAsOnTheCpu) {
    // Kept out of itself: its particles touch each other, which the two solvers do in different ways, when they do. Hanging and
    // carried, they do not.
    auto kept{SmallCloth};
    kept.CollidesWithItself = true;
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, kept)};
    Run(10);
    ASSERT_LT(LargestShapeDifference(), Near);
    const auto lowest{GpuParticlesOf(cloth).back()};
    // Somewhere else, turned around, all at once; and then dragged fast.
    Move(cloth, Transform{{3.f, 1.f, -2.f}, glm::angleAxis(glm::radians(120.f), glm::vec3{0.f, 1.f, 0.f})});
    Frame();
    EXPECT_LT(LargestShapeDifference(), Near);
    EXPECT_GT(glm::distance(GpuParticlesOf(cloth).back(), lowest), 3.f) << "all of it went";
    for (int frame{1}; frame <= 5; ++frame) {
        Move(cloth, Transform{{3.f + 0.3f * static_cast<float>(frame), 1.f, -2.f}, glm::angleAxis(glm::radians(120.f), glm::vec3{0.f, 1.f, 0.f})});
        Frame();
    }
    EXPECT_LT(LargestShapeDifference(), Near);
}

TEST_F(GpuPhysicsSystemTest, ARopeThatCollidesWithItselfDoesNotFallIntoItself) {
    MakeFloor();
    // Made downwards from 30 cm over the floor, 2 m long: most of it is under the floor, comes out of it where it is, and heaps
    // up there on itself.
    const auto down{glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 0.f, 1.f})};
    const auto rope{InBothAsEffect([&](entt::registry& registry) {
        const auto entity{registry.create()};
        TransformUtils::AddTransform(registry, entity, Transform{{0.f, 0.3f, 0.f}, down});
        PhysicsFactory::AddRope(registry, entity, {.Length = 2.f, .Segments = 20, .Mass = 0.5f, .Radius = 0.02f, .CollidesWithItself = true});
        return entity;
    })};
    // Of the length of a segment, how far the two particles that are the closest are: of the ones that no segment links.
    const auto closest{[&] {
        const auto particles{GpuParticlesOf(rope)};
        auto least{1.f};
        for (auto i{0uz}; i < particles.size(); ++i) {
            for (auto j{i + 2}; j < particles.size(); ++j) {
                least = std::min(least, glm::distance(particles[i], particles[j]) / 0.1f);
            }
        }
        return least;
    }};
    auto least{1.f};
    for (int frame{0}; frame < 240; ++frame) {
        Frame();
        least = std::min(least, closest());
    }
    // Measured: 0.53 at the least and 0.88 when it lies, of 0.79 and 0.98 on the CPU: softer, all its particles pushed at once.
    // One that goes through itself is all in one place (0.00).
    EXPECT_GT(least, 0.4f);
    EXPECT_GT(closest(), 0.8f);
}

TEST_F(GpuPhysicsSystemTest, AClothIsMadeAgainWhenItsDescriptionIsReplacedAsOnTheCpu) {
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, SmallCloth)};
    const auto rope{MakeRope({3.f, 2.f, 0.f})};
    Run(10);
    // 81 particles and the 5 of the rope.
    ASSERT_EQ(GpuSolver->GetParticleCount(), 86u);
    // Larger, with fewer squares, in both scenes; and the rope goes.
    auto other{SmallCloth};
    other.Size = {2.f, 3.f};
    other.Segments = {4, 6};
    for (auto* const world : {&Gpu, &Cpu}) {
        PhysicsFactory::AddCloth(world->Registry, cloth, other);
        world->Registry.remove<Rope>(rope);
    }
    Run(10);
    EXPECT_EQ(GpuRangeOf(cloth).Count, 35u);
    EXPECT_FALSE(Gpu.Registry.all_of<EffectBody>(rope));
    EXPECT_LT(LargestShapeDifference(), Near);
    EXPECT_LT(LargestLineDifference(), Near);
    // The places of the two on the GPU are free: the cloth and the next rope are in them, and no more were made.
    const auto next{MakeRope({6.f, 2.f, 0.f})};
    Frame();
    EXPECT_LE(GpuRangeOf(next).First + GpuRangeOf(next).Count, 86u);
    EXPECT_EQ(GpuSolver->GetParticleCount(), 86u);
}

TEST_F(GpuPhysicsSystemTest, TheFixedParticlesOfAClothStopAtTheFloorThatItsEntityGoesUnderAsOnTheCpu) {
    MakeFloor();
    // Thick, so that the floor stops it, and going through itself: nothing here is solved differently by the two solvers.
    auto thick{SmallCloth};
    thick.Radius = 0.02f;
    const auto cloth{MakeCloth(Transform{{0.f, 1.f, 0.f}}, thick)};
    Run(5);
    // A meter under the floor and back, a little in each frame.
    for (int frame{1}; frame <= 20; ++frame) {
        Move(cloth, Transform{{0.2f, 1.f - 0.1f * static_cast<float>(frame), 0.f}});
        Frame();
    }
    EXPECT_VEC3_NEAR(GpuParticlesOf(cloth)[0], glm::vec3(-0.3f, 0.02f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(GpuParticlesOf(cloth)[8], glm::vec3(0.7f, 0.02f, 0.f), 1e-5f);
    EXPECT_LT(LargestShapeDifference(), 1e-3f);
    for (int frame{1}; frame <= 20; ++frame) {
        Move(cloth, Transform{{0.2f, -1.f + 0.1f * static_cast<float>(frame), 0.f}});
        Frame();
    }
    EXPECT_VEC3_NEAR(GpuParticlesOf(cloth)[0], glm::vec3(-0.3f, 1.f, 0.f), 1e-5f);
    // Dragged over the floor, which holds it with its friction, and lifted from it: what the two round differently grows
    // (measured: 5 mm).
    EXPECT_LT(LargestShapeDifference(), 0.02f);
}

TEST_F(GpuPhysicsSystemTest, AClothTeleportedUnderAFloorComesOutOfItWithoutFallingIntoItself) {
    MakeFloor();
    // As Cloth makes it by default, hanging 2.5 m over the floor: 21 by 21 particles, kept 10 cm apart.
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    Run(60);
    // Its entity put near the floor all at once, as moved while the simulation is paused: the cloth goes with it as it hangs,
    // most of it under the floor.
    Move(cloth, Transform{{0.f, 0.3f, 1.f}});
    // Of how far its particles are kept, how far the two that are the closest are: of the ones that are not next to each other
    // on a thread.
    const auto closest{[](const std::span<const glm::vec3> particles) {
        auto least{1.f};
        for (uint32_t i{0}; i < particles.size(); ++i) {
            for (auto j{i + 1}; j < particles.size(); ++j) {
                const auto apart{glm::abs(glm::ivec2{i % 21, i / 21} - glm::ivec2{j % 21, j / 21})};
                if (apart.x + apart.y > 1) {
                    least = std::min(least, glm::distance(particles[i], particles[j]) / 0.1f);
                }
            }
        }
        return least;
    }};
    auto least{1.f};
    auto leastOnTheCpu{1.f};
    auto lowest{0.f};
    for (int frame{0}; frame < 90; ++frame) {
        Frame();
        least = std::min(least, closest(GpuParticlesOf(cloth)));
        leastOnTheCpu = std::min(leastOnTheCpu, closest(std::span{Cpu.Drawn.Positions}.first(21 * 21)));
        if (frame == 0) {
            lowest = std::ranges::min(GpuParticlesOf(cloth), {}, &glm::vec3::y).y;
        }
    }
    EXPECT_LT(lowest, -0.5f) << "under the floor after the first step: it comes out a little at a time";
    // Measured: 0.74 and 0.76. Taken out of the floor all at once, all of it on the floor in a substep: 0.40 and 0.05, and it
    // went through itself 80 and 426 times (see the measure at the end of this file).
    EXPECT_GT(least, 0.6f);
    EXPECT_GT(leastOnTheCpu, 0.6f);
    for (const auto particle : GpuParticlesOf(cloth)) {
        ASSERT_GT(particle.y, 0.019f) << "out of the floor in the end";
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The spheres and the boxes
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, ABoxThatMovesCarriesTheClothThatLiesOnItAsOnTheCpu) {
    const auto box{MakeBoxCollider(Transform{{0.f, -0.5f, 0.f}}, {1.f, 0.5f, 1.f})};
    const auto cloth{MakeCloth(Transform{{0.f, 0.3f, -0.5f}}, LooseCloth)};
    Run(40);
    for (const auto particle : GpuParticlesOf(cloth)) {
        ASSERT_NEAR(particle.y, 0.02f, 1e-3f) << "on the box, with its thickness";
    }
    // Up, sideways and around, with the friction of the settings.
    glm::vec3 position{0.f, -0.5f, 0.f};
    for (int frame{1}; frame <= 20; ++frame) {
        position += glm::vec3{1.f, 2.f, 0.f} * Step;
        Move(box, Transform{position, glm::angleAxis(glm::radians(static_cast<float>(frame)), glm::vec3{0.f, 1.f, 0.f})});
        Frame();
        ASSERT_LT(LargestLineDifference(), 1e-3f) << "frame " << frame;
    }
    for (const auto particle : GpuParticlesOf(cloth)) {
        ASSERT_NEAR(particle.y, position.y + 0.52f, 5e-3f);
    }
    EXPECT_GT(GpuParticlesOf(cloth)[40].x, 0.2f) << "carried sideways";
    EXPECT_GT(FastestUp(cloth), 1.9f);
}

TEST_F(GpuPhysicsSystemTest, CollidersThatComeAndGoLeaveTheOtherSolidsWhereTheyAre) {
    MakeBoxCollider(Transform{{0.f, -0.5f, 0.f}}, {1.f, 0.5f, 1.f});
    const auto cloth{MakeCloth(Transform{{0.f, 0.1f, -0.5f}}, LooseCloth)};
    Run(40);
    const auto atRest{[&] {
        for (const auto particle : GpuParticlesOf(cloth)) {
            ASSERT_NEAR(particle.y, 0.02f, 1e-3f);
        }
        EXPECT_LT(FastestUp(cloth), 1e-2f);
    }};
    // Far under it: were the solid of one taken for the solid of the other, it would come through the cloth in a step.
    const auto sphere{MakeSphereCollider(Transform{{0.f, -30.f, 0.f}}, 0.5f)};
    Frame();
    atRest();
    Destroy(sphere);
    Frame();
    atRest();
    EXPECT_LT(LargestShapeDifference(), Near);
}

// ---------------------------------------------------------------------------------------------------------------------
// The objects touch each other
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, AClothLiesOnAnotherOne) {
    MakeFloor();
    const auto lower{MakeCloth(Transform{{0.f, 0.5f, 0.f}}, LooseCloth)};
    const auto upper{MakeCloth(Transform{{0.f, 0.8f, 0.f}}, LooseCloth)};
    Run(120);
    // Each particle of the upper one on the same particle of the lower one, which is on the floor: 4 cm thick each.
    for (const auto particle : GpuParticlesOf(lower)) {
        ASSERT_NEAR(particle.y, 0.02f, 2e-3f);
    }
    for (const auto particle : GpuParticlesOf(upper)) {
        ASSERT_NEAR(particle.y, 0.06f, 4e-3f);
    }
}

TEST_F(GpuPhysicsSystemTest, AClothThatFoldsOnTheFloorStaysOutOfItself) {
    MakeFloor();
    // Let go nearly upright over the floor, it lands on an edge and falls in a heap: as a cloth is, unless it is told to go
    // through itself.
    Cloth falling{.Size = {1.f, 1.f}, .Segments = {10, 10}, .Mass = 0.5f, .Pins = ClothPins::None};
    ASSERT_TRUE(falling.CollidesWithItself);
    const auto upright{glm::angleAxis(glm::radians(85.f), glm::vec3{1.f, 0.f, 0.f})};
    const auto cloth{MakeCloth(Transform{{0.f, 1.2f, 0.f}, upright}, falling)};
    falling.CollidesWithItself = false;
    const auto through{MakeCloth(Transform{{5.f, 1.2f, 0.f}, upright}, falling)};

    // Of how far two particles are kept (as its squares are large), how far the two that are the closest are: of the ones that
    // are not next to each other on a thread.
    const auto closest{[&](const entt::entity entity) {
        const auto particles{GpuParticlesOf(entity)};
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
    auto least{1.f};
    for (int frame{0}; frame < 240; ++frame) {
        Frame();
        least = std::min(least, closest(cloth));
    }
    // Measured: 0.97 at the least while it falls, 1 when it lies; and 0.07 for the one that goes through itself.
    EXPECT_GT(least, 0.8f);
    EXPECT_GT(closest(cloth), 0.9f);
    EXPECT_LT(closest(through), 0.3f) << "the one that goes through itself does";
}

TEST_F(GpuPhysicsSystemTest, LooseParticlesPileUpOnACloth) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 0.02f, -0.5f}}, LooseCloth)};
    // Over the middle of the cloth, the sphere in the middle of each layer over a particle of it: a sphere at rest on the floor
    // there, 8 cm from that particle, is in the cloth. They push its particles aside, and lie between them.
    const auto block{MakeLooseParticles({0.f, 0.6f, 0.f})};
    Run(180);
    const auto spheres{GpuParticlesOf(block)};
    for (auto i{0uz}; i < spheres.size(); ++i) {
        ASSERT_GE(spheres[i].y, 0.1f - 1e-3f) << "sphere " << i << " is in the floor";
        for (auto j{i + 1}; j < spheres.size(); ++j) {
            ASSERT_GE(glm::distance(spheres[i], spheres[j]), 0.2f * 0.97f) << i << " and " << j;
        }
        for (const auto particle : GpuParticlesOf(cloth)) {
            ASSERT_GE(glm::distance(spheres[i], particle), 0.12f * 0.9f) << "sphere " << i << " is in the cloth";
        }
    }
}

TEST_F(GpuPhysicsSystemTest, TheFixedParticlesOfAClothThatIsGoneHoldNothing) {
    auto pinned{SmallCloth};
    pinned.Pins = ClothPins::Edge;
    const auto cloth{MakeCloth(Transform{}, pinned)};
    Run(2);
    const auto places{GpuRangeOf(cloth)};
    // Its entity stays where it is, without the cloth.
    for (auto* const world : {&Gpu, &Cpu}) {
        world->Registry.remove<Cloth, ParticleBody, EffectBody>(cloth);
    }

    // As many particles as the cloth had: they take their places, where its pins were.
    auto loose{SmallCloth};
    loose.Pins = ClothPins::None;
    const auto falling{MakeCloth(Transform{}, loose)};
    Frame(0);
    ASSERT_EQ(GpuRangeOf(falling).First, places.First);
    const std::vector<glm::vec3> before{GpuParticlesOf(falling).begin(), GpuParticlesOf(falling).end()};
    Run(30);
    const auto after{GpuParticlesOf(falling)};
    for (auto i{0uz}; i < before.size(); ++i) {
        ASSERT_LT(after[i].y, before[i].y - 1.f) << "particle " << i << " does not fall";
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The floors
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, AClothThatNothingHoldsFallsOntoTheFloorAndLiesOnIt) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 0.5f, 0.f}}, LooseCloth)};
    Run(120);
    for (const auto particle : GpuParticlesOf(cloth)) {
        ASSERT_NEAR(particle.y, 0.02f, 1e-3f) << "on the floor, with its thickness";
    }
    EXPECT_LT(LargestShapeDifference(), Near);
}

TEST_F(GpuPhysicsSystemTest, AFloorThatRisesThrowsTheClothThatLiesOnIt) {
    const auto floor{MakeFloor()};
    const auto cloth{MakeCloth(Transform{{0.f, 0.02f, 0.f}}, LooseCloth)};
    Run(30);
    // 3 m/s: 5 cm in each frame.
    auto height{0.f};
    for (int frame{0}; frame < 12; ++frame) {
        height += 0.05f;
        Move(floor, Transform{{0.f, height, 0.f}});
        Run(1);
    }
    for (const auto particle : GpuParticlesOf(cloth)) {
        ASSERT_NEAR(particle.y, height + 0.02f, 2e-3f);
    }
    // The floor goes there during the step, and what lies on it goes as fast.
    EXPECT_NEAR(FastestUp(cloth), 3.f, 0.05f);
    EXPECT_LT(LargestShapeDifference(), Near);
}

TEST_F(GpuPhysicsSystemTest, CollidersThatComeAndGoLeaveTheOtherPlanesWhereTheyAre) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 0.02f, 0.f}}, LooseCloth)};
    Run(30);
    const auto atRest{[&] {
        for (const auto particle : GpuParticlesOf(cloth)) {
            ASSERT_NEAR(particle.y, 0.02f, 1e-3f);
        }
        EXPECT_LT(FastestUp(cloth), 1e-3f);
    }};
    // 5 m under the floor: were the plane of one taken for the plane of the other, it would come back up through the cloth in a step.
    const auto other{MakeFloor(Transform{{0.f, -5.f, 0.f}})};
    Run(1);
    atRest();
    Destroy(other);
    Run(1);
    atRest();
}

TEST_F(GpuPhysicsSystemTest, AFloorThatAppearsOverAClothTakesItOutWithoutThrowingIt) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 0.02f, 0.f}}, LooseCloth)};
    Run(30);
    MakeFloor(Transform{{0.f, 2.f, 0.f}});
    auto fastestUp{0.f};
    for (int frame{0}; frame < 30; ++frame) {
        Run(1);
        fastestUp = std::max(fastestUp, FastestUp(cloth));
    }
    for (const auto particle : GpuParticlesOf(cloth)) {
        ASSERT_NEAR(particle.y, 2.02f, 2e-3f);
    }
    // 2 m in a step would be 120 m/s.
    EXPECT_LT(fastestUp, 1.f);
}

TEST_F(GpuPhysicsSystemTest, AFloorThatMovedBeforeTheFirstClothDoesNotThrowIt) {
    // Nothing on the GPU yet: its solver has no particles to move, and the floor moves all the same.
    const auto floor{MakeFloor()};
    Run(2);
    Move(floor, Transform{{0.f, 2.f, 0.f}});
    Run(2);

    const auto cloth{MakeCloth(Transform{{0.f, 2.02f, 0.f}}, LooseCloth)};
    auto fastestUp{0.f};
    for (int frame{0}; frame < 30; ++frame) {
        Run(1);
        fastestUp = std::max(fastestUp, FastestUp(cloth));
    }
    for (const auto particle : GpuParticlesOf(cloth)) {
        ASSERT_NEAR(particle.y, 2.02f, 1e-3f);
    }
    // A floor still on its way from where it was made would get there in the first step of the cloth, at 120 m/s.
    EXPECT_LT(fastestUp, 1e-2f);
    EXPECT_LT(LargestShapeDifference(), Near);
}

// ---------------------------------------------------------------------------------------------------------------------
// The particles stay on the GPU
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, TheStateSaysWhereTheParticlesOfTheEffectsAre) {
    MakeRope({-5.f, 0.f, 0.f});
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, SmallCloth)};
    ChangeSettings([](PhysicsSettings& settings) { settings.Origin = {1.f, 2.f, 3.f}; });
    Frame(1, 0.25f);

    EXPECT_TRUE(Gpu.Drawn.Objects.empty());
    EXPECT_TRUE(Gpu.Drawn.Positions.empty());
    EXPECT_EQ(GpuRangeOf(cloth).First, 5u) << "after the rope";
    EXPECT_EQ(GpuRangeOf(cloth).Count, 81u);
    EXPECT_EQ(Gpu.EffectsState.PositionBuffer, &GpuSolver->GetPositionBuffer());
    EXPECT_EQ(Gpu.EffectsState.PreviousPositionBuffer, &GpuSolver->GetPreviousPositionBuffer());
    EXPECT_EQ(Gpu.EffectsState.ParticleCount, GpuSolver->GetParticleCount());
    EXPECT_EQ(Gpu.EffectsState.Alpha, 0.25f);
    EXPECT_EQ(Gpu.EffectsState.Origin, glm::vec3(1.f, 2.f, 3.f));
    EXPECT_LT(LargestShapeDifference(), Near);

    // It names the buffers of the solver: nothing is left of them when the system goes.
    Gpu.Effects.reset();
    EXPECT_EQ(Gpu.EffectsState.PositionBuffer, nullptr);
    EXPECT_EQ(Gpu.EffectsState.ParticleCount, 0u);
}

TEST_F(GpuPhysicsSystemTest, WithoutEffectsNothingIsOnTheGpu) {
    Frame();
    EXPECT_EQ(Gpu.EffectsState.PositionBuffer, nullptr);
    EXPECT_EQ(Gpu.EffectsState.ParticleCount, 0u);
}

TEST_F(GpuPhysicsSystemTest, TheParticlesAreNotReadBackToDrawTheCloths) {
    ShowPhysicsLines(false);
    MakeRope({0.f, 0.f, 0.f});
    MakeCloth(Transform{{5.f, 3.f, 0.f}}, SmallCloth);
    Run(10);
    Frame(3);
    Frame(0);
    EXPECT_EQ(GpuSolver->GetReadCount(), 0u);
    EXPECT_LT(GpuSolver->ReadPositions()[4].y, -0.1f) << "simulated all the same";
}

TEST_F(GpuPhysicsSystemTest, TheDebugLinesAreDrawnWhereTheParticlesAreWithoutReadingThemBack) {
    const auto rope{MakeRope({0.f, 0.f, 0.f}, {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.05f})};
    MakeFloor(Transform{{0.f, -5.f, 0.f}});
    Run(10);
    Frame(3, 0.25f);
    EXPECT_EQ(GpuSolver->GetReadCount(), 0u);
    // The lines of the floor are written here, as the ones of the scene on the CPU. The ones of the particles are not.
    EXPECT_EQ(Gpu.Debug.Lines.size(), 22u);
    EXPECT_EQ(Cpu.Debug.Lines.size(), 22u + 4u + 5u * 3u);
    // Who draws them is told where they are: all the particles and the constraints of the solver, in its buffers.
    EXPECT_EQ(Gpu.Lines.PositionBuffer, &GpuSolver->GetPositionBuffer());
    EXPECT_EQ(Gpu.Lines.PreviousPositionBuffer, &GpuSolver->GetPreviousPositionBuffer());
    EXPECT_EQ(Gpu.Lines.RadiusBuffer, &GpuSolver->GetVelocityBuffer());
    EXPECT_NE(Gpu.Lines.ConstraintBuffer, nullptr);
    EXPECT_EQ(Gpu.Lines.ParticleCount, GpuSolver->GetParticleCount());
    EXPECT_EQ(Gpu.Lines.ConstraintCount, GpuSolver->GetDistanceConstraints().size());
    EXPECT_EQ(Gpu.Lines.Alpha, 0.25f);
    // The scene on the CPU has nothing there.
    EXPECT_EQ(Cpu.Lines.ParticleCount, 0u);
    EXPECT_EQ(Cpu.Lines.ConstraintCount, 0u);
    // A line along each segment and a cross on each particle, where the ones of the CPU are.
    EXPECT_EQ(GpuLines().size(), Cpu.Debug.Lines.size());
    EXPECT_LT(LargestLineDifference(), Near);
    EXPECT_GT(GpuRangeOf(rope).Count, 0u);
}

TEST_F(GpuPhysicsSystemTest, NothingIsDrawnOfTheParticlesWhenTheLinesAreNotWanted) {
    MakeRope({0.f, 0.f, 0.f});
    Run(2);
    ASSERT_GT(Gpu.Lines.ConstraintCount, 0u);
    ShowPhysicsLines(false);
    Frame();
    EXPECT_EQ(Gpu.Lines.ParticleCount, 0u);
    EXPECT_EQ(Gpu.Lines.ConstraintCount, 0u);
}

TEST_F(GpuPhysicsSystemTest, TheConstraintsThatAreDrawnAreTheOnesOfNow) {
    // Its first row is held: the constraints between two fixed particles move nothing, and are drawn all the same.
    auto held{SmallCloth};
    held.Pins = ClothPins::Edge;
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, held)};
    Run(2);
    const auto drawn{GpuLines().size()};
    EXPECT_EQ(drawn, Cpu.Debug.Lines.size());
    EXPECT_LT(LargestLineDifference(), Near);
    // Another object, and one less: the lines follow.
    MakeRope({5.f, 0.f, 0.f});
    Frame();
    EXPECT_EQ(GpuLines().size(), drawn + 4);
    EXPECT_LT(LargestLineDifference(), Near);
    Destroy(cloth);
    Frame();
    EXPECT_EQ(GpuLines().size(), 4u);
    EXPECT_LT(LargestLineDifference(), Near);
}

TEST_F(GpuPhysicsSystemTest, WhatStartsToBeDrawnIsDrawnBetweenTheLastTwoSteps) {
    ShowPhysicsLines(false);
    MakeRope({0.f, 0.f, 0.f});
    Run(30);

    // In a frame without steps too: where the particles were before the last step is kept on the GPU, whoever looks at them.
    ShowPhysicsLines(true);
    Frame(0, 0.5f);
    ASSERT_EQ(GpuLines().size(), 4u);
    EXPECT_LT(LargestLineDifference(), Near);

    Frame(1, 0.25f);
    EXPECT_LT(LargestLineDifference(), Near);
}

// ---------------------------------------------------------------------------------------------------------------------
// How often a cloth goes through itself: a measure, not a test. Disabled: run it with
// --gtest_also_run_disabled_tests --gtest_filter=*ClothThroughItself*
// ---------------------------------------------------------------------------------------------------------------------
//
// Measured on 2026-12-04 (Release), the default cloth (21 x 21 particles, 10 cm apart, 10 substeps), on the GPU and on the CPU:
// how many times a particle went through a triangle of its cloth. Now: none, in every scene, on both; but 4 and 5 when its
// entity is taken under the floor and back and 2 and 2 into a box, with no two particles closer than 0.8 of how far they are
// kept, which is too far for one to be through a square of the others: counted by this measure, which takes a triangle to move
// without turning.
// Before, when nothing limited how fast a particle of the cloth goes:
//   let go upright over the floor         0 and 0 times
//   let go over a sphere                  0 and 0
//   a ball pushed through it              0 and 0
//   dragged at 6 m/s at the most          0 and 0
//   dragged at 12 m/s                     7 and 15
//   dragged at 24 m/s                     102 and 146
//   dragged at 48 m/s                     19227 and 25310, and it stayed knotted
//   its entity moved all at once          864 and 1700, and it stayed knotted
//   its entity put on the floor at once   99 and 204
// What was across stayed across: two particles are kept apart, on whichever side of each other they are. So it is kept from
// getting there, in three ways, each of which these scenes needed:
// - its particles go no further than a fifth of how far they are kept in a substep (VE::Particle::SelfTravelShare). Alone:
//   moved all at once 190 and 162 times, still knotted, and dragged 54 to 353 times, because its fixed particles still went as fast as
//   its entity, and pulled it by its threads;
// - what its entity does beyond a quarter of that teleports it as a whole (ParticleObjects::_teleport). With it: none, but put on
//   the floor 80 and 426 times, teleported under the floor and taken out of it in one substep, all of it on the same line. With the
//   fixed particles left a half of what the particles may do instead of a quarter, dragged 0 to 8 times; with all of it, 1 to 11;
// - out of a collider it is in, it comes as fast as it may go and no faster (PushOut() of ParticleColliders.glsl). With it: none.
// And a fourth, found by the user with the gizmo: its entity taken slowly a meter under the floor and back, 237 and 231 times,
// and it stayed knotted; into a box and out of its side, 27 and 74. Its fixed particles went where its entity was, through the floor
// that stopped the rest of it, and pulled all of it to one place.
// - its fixed particles do not go into a collider (ParticleObjects::_moveFixedParticles). With it: the 4 and 5, and 2 and 2, above.

namespace {

struct ThroughItself {
    // How many times a particle went through a triangle of the cloth.
    int Crossings{};

    // Of how far two particles are kept, how far the two closest ones were, at the least.
    float Least{1.f};

    // When the scene ends: the same, how many pairs are closer than 0.9 of it, and how fast the particles go on average.
    float LeastAtEnd{1.f};
    int CloseAtEnd{};
    float SpeedAtEnd{};
};

// The particles along a side of the default cloth, and how far apart they are kept.
constexpr int ClothSide{21};
constexpr float KeptApart{0.1f};

// Whether the segment goes through the triangle.
bool Crosses(const glm::vec3 from, const glm::vec3 to, const glm::vec3 a, const glm::vec3 b, const glm::vec3 c) {
    const auto normal{glm::cross(b - a, c - a)};
    const auto before{glm::dot(from - a, normal)};
    const auto after{glm::dot(to - a, normal)};
    if (before * after >= 0.f) {
        return false;
    }
    const auto point{from + (to - from) * (before / (before - after))};
    const auto isInside{[&](const glm::vec3 p, const glm::vec3 q) { return glm::dot(glm::cross(q - p, point - p), normal) >= 0.f; }};
    return isInside(a, b) && isInside(b, c) && isInside(c, a);
}

// before, now: where the particles of the cloth were a step ago, and are.
void Measure(ThroughItself& measure, const std::span<const glm::vec3> before, const std::span<const glm::vec3> now, const bool isEnd) {
    const auto at{[](const int column, const int row) { return row * ClothSide + column; }};
    for (int row{0}; row + 1 < ClothSide; ++row) {
        for (int column{0}; column + 1 < ClothSide; ++column) {
            const std::array corners{at(column, row), at(column + 1, row), at(column, row + 1), at(column + 1, row + 1)};
            for (const auto& triangle : {std::array{corners[0], corners[1], corners[3]}, std::array{corners[0], corners[3], corners[2]}}) {
                const auto a{now[triangle[0]]};
                const auto b{now[triangle[1]]};
                const auto c{now[triangle[2]]};
                // The particle as the triangle saw it move: the triangle moved too (not how it turned).
                const auto moved{(a + b + c - before[triangle[0]] - before[triangle[1]] - before[triangle[2]]) / 3.f};
                for (int particle{0}; particle < ClothSide * ClothSide; ++particle) {
                    // Not its own triangles, nor the ones next to them, whose plane it is in.
                    const auto particleColumn{particle % ClothSide};
                    const auto particleRow{particle / ClothSide};
                    if (particleColumn >= column - 1 && particleColumn <= column + 2 && particleRow >= row - 1 && particleRow <= row + 2) {
                        continue;
                    }
                    measure.Crossings += Crosses(before[particle] + moved, now[particle], a, b, c) ? 1 : 0;
                }
            }
        }
    }
    auto least{1.f};
    auto close{0};
    for (int i{0}; i < ClothSide * ClothSide; ++i) {
        for (auto j{i + 1}; j < ClothSide * ClothSide; ++j) {
            // Not the ones next to each other on a thread, which are kept by it.
            const auto apart{glm::abs(glm::ivec2{i % ClothSide, i / ClothSide} - glm::ivec2{j % ClothSide, j / ClothSide})};
            if (apart.x + apart.y > 1) {
                const auto ratio{glm::distance(now[i], now[j]) / KeptApart};
                least = std::min(least, ratio);
                close += ratio < 0.9f ? 1 : 0;
            }
        }
    }
    measure.Least = std::min(measure.Least, least);
    if (isEnd) {
        measure.LeastAtEnd = least;
        measure.CloseAtEnd = close;
        auto speed{0.f};
        for (int i{0}; i < ClothSide * ClothSide; ++i) {
            speed += glm::distance(now[i], before[i]) / Step;
        }
        measure.SpeedAtEnd = speed / static_cast<float>(ClothSide * ClothSide);
    }
}

class DISABLED_ClothThroughItself : public GpuPhysicsSystemTest {
protected:
    // Runs the two scenes, in which the cloth is the only one, and prints what it did in each. change: what happens before each
    // frame, given its number.
    template<typename Change>
    void RunScene(const char* const name, const entt::entity cloth, const int frames, const Change& change) {
        if (IsSkipped()) {
            return;
        }
        ThroughItself gpu{};
        ThroughItself cpu{};
        std::vector<glm::vec3> gpuBefore{};
        std::vector<glm::vec3> cpuBefore{};
        for (int frame{0}; frame < frames; ++frame) {
            change(frame);
            Frame();
            const auto gpuParticles{GpuParticlesOf(cloth)};
            const std::vector<glm::vec3> gpuNow(gpuParticles.begin(), gpuParticles.end());
            const std::vector<glm::vec3> cpuNow(Cpu.Drawn.Positions.begin(), Cpu.Drawn.Positions.begin() + ClothSide * ClothSide);
            if (frame > 0) {
                Measure(gpu, gpuBefore, gpuNow, frame + 1 == frames);
                Measure(cpu, cpuBefore, cpuNow, frame + 1 == frames);
            }
            gpuBefore = gpuNow;
            cpuBefore = cpuNow;
        }
        for (const auto& [solver, measure] : {std::pair{"GPU", gpu}, std::pair{"CPU", cpu}}) {
            std::printf("%-12s %s: through itself %5d times | closest %.2f | at the end: closest %.2f, %4d pairs closer than 0.9, %.4f m/s\n", name, solver,
                        measure.Crossings, measure.Least, measure.LeastAtEnd, measure.CloseAtEnd, measure.SpeedAtEnd);
        }
    }
};

class DISABLED_ClothThroughItselfDragged : public DISABLED_ClothThroughItself, public testing::WithParamInterface<float> {};

}

TEST_F(DISABLED_ClothThroughItself, LetGoUpright) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 2.3f, 0.f}, glm::angleAxis(glm::radians(85.f), glm::vec3{1.f, 0.f, 0.f})}, Cloth{.Pins = ClothPins::None})};
    RunScene("upright", cloth, 360, [](int) {});
}

TEST_F(DISABLED_ClothThroughItself, LetGoOverASphere) {
    MakeFloor();
    MakeSphereCollider(Transform{{0.f, 0.6f, 1.f}}, 0.5f);
    const auto cloth{MakeCloth(Transform{{0.f, 2.f, 0.f}}, Cloth{.Pins = ClothPins::None})};
    RunScene("on a sphere", cloth, 360, [](int) {});
}

TEST_F(DISABLED_ClothThroughItself, ABallPushedThroughIt) {
    MakeFloor();
    const auto ball{MakeSphereCollider(Transform{{0.f, 1.5f, -3.f}}, 0.4f)};
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    RunScene("ball", cloth, 480, [&](const int frame) {
        if (frame >= 120 && frame < 360) {
            const auto seconds{static_cast<float>(frame - 120) / 60.f};
            Move(ball, Transform{{0.f, 1.5f, 3.f * std::sin(seconds * 3.f)}});
        }
    });
}

// Hangs, then its entity goes back and forth 1.5 m along Z while it turns, as with the gizmo, then it is left alone. The
// parameter: how fast, in radians per second: the entity goes 1.5 times that, in meters per second, at the most.
TEST_P(DISABLED_ClothThroughItselfDragged, Dragged) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    const auto rate{GetParam()};
    const auto name{std::format("dragged x{:.0f}", rate)};
    RunScene(name.c_str(), cloth, 480, [&](const int frame) {
        if (frame >= 120 && frame < 300) {
            const auto seconds{static_cast<float>(frame - 120) / 60.f};
            Move(cloth, Transform{{0.f, 2.5f, 1.5f * std::sin(seconds * rate)}, glm::angleAxis(seconds * rate * 0.5f, glm::vec3{0.f, 1.f, 0.f})});
        }
    });
}

INSTANTIATE_TEST_SUITE_P(Speeds, DISABLED_ClothThroughItselfDragged, testing::Values(4.f, 8.f, 16.f, 32.f));

// As an entity that is moved while the simulation is paused, or with a jerk of the mouse.
TEST_F(DISABLED_ClothThroughItself, ItsEntityMovedAllAtOnce) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    RunScene("moved", cloth, 480, [&](const int frame) {
        if (frame == 120) {
            Move(cloth, Transform{{0.f, 2.5f, 3.f}});
        }
        if (frame == 180) {
            Move(cloth, Transform{{2.f, 1.5f, 0.f}, glm::angleAxis(2.f, glm::vec3{0.f, 1.f, 0.f})});
        }
        if (frame == 240) {
            Move(cloth, Transform{{0.f, 2.5f, 0.f}});
        }
    });
}

// The cloth piles up under what holds it, and is pulled out of the pile.
TEST_F(DISABLED_ClothThroughItself, ItsEntityPutOnTheFloorAtOnce) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    RunScene("to the floor", cloth, 480, [&](const int frame) {
        if (frame == 120) {
            Move(cloth, Transform{{0.f, 0.3f, 1.f}});
        }
        if (frame == 240) {
            Move(cloth, Transform{{0.f, 2.5f, 0.f}});
        }
    });
}

// As with the gizmo: its entity taken under the floor, slowly, kept there and brought back up.
TEST_F(DISABLED_ClothThroughItself, ItsEntityTakenUnderTheFloorAndBack) {
    MakeFloor();
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    RunScene("under, back", cloth, 600, [&](const int frame) {
        // 1.5 m/s down to a meter under the floor, a second there, and back.
        const auto down{std::clamp(static_cast<float>(frame - 120) / 140.f, 0.f, 1.f)};
        const auto up{std::clamp(static_cast<float>(frame - 320) / 140.f, 0.f, 1.f)};
        Move(cloth, Transform{{0.3f * (down - up), 2.5f - 3.5f * (down - up), 0.f}});
    });
}

// The same into a box, from above, and out of its side.
TEST_F(DISABLED_ClothThroughItself, ItsEntityTakenIntoABoxAndOut) {
    MakeFloor();
    MakeBoxCollider(Transform{{0.f, 0.5f, 0.f}}, {1.5f, 0.5f, 1.5f});
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, Cloth{})};
    RunScene("into a box", cloth, 600, [&](const int frame) {
        const auto down{std::clamp(static_cast<float>(frame - 120) / 140.f, 0.f, 1.f)};
        const auto out{std::clamp(static_cast<float>(frame - 320) / 140.f, 0.f, 1.f)};
        Move(cloth, Transform{{3.f * out, 3.f - 2.5f * down + 2.f * out, 0.f}});
    });
}

// A collider that moves into the cloth, as with the gizmo. Measured on 2026-12-04, on the GPU and on the CPU, how many times a
// particle went through a triangle of its cloth, with 10 substeps in every step:
//   a box pushed through it and back, at 2, 5 and 10 m/s                0 and 0
//   at 20 m/s                                                            105 and 16
//   at 40 m/s                                                            32 and 117
//   a box brought under it and left there, at 2 to 40 m/s                0 and 0
//   a box moved around in it by hand, from a place to another: at 3 m/s  0 and 0
//   at 13 m/s                                                            40 and 11
//   at 26 m/s                                                            106 and 83
//   at 52 m/s                                                            303 and 295, and it stays knotted on the GPU
// A collider that goes faster than the particles of the cloth may (12 m/s with 10 substeps) pushes them further in a substep
// than they may go, and through the rest of the cloth, which then hangs knotted on the collider. With more substeps they may go
// faster: moved around at 13 m/s, 6 and 1 times with 25 substeps and 4 and 0 with 50; at 26 m/s, 0 and 13, and 14 and 4; at
// 52 m/s, 126 and 71, and 122 and 46. Not none: a cloth held by its corners that a box pushes further than it reaches cannot be
// where both want it, at any speed.
// So a step in which a collider goes further than they may has more substeps since then: as many as it takes, up to 30
// (ParticleObjects::FindSubsteps(), PhysicsSettings::MaxSubsteps). Measured the same day with that: pushed through at 20 m/s,
// 0 and 0 (0 or 1 on the GPU, which differs from a run to the next); at 40 m/s, 9 to 14 and 1. Moved around by hand, the
// average of six other walks (the seeds 1 to 6 in place of 11), before and since: at 13 m/s, 3 and 1, then 0 and 2; at 26 m/s,
// 24 and 22, then 6 and 9; at 52 m/s, which would take 44 substeps, 256 and 218, then 30 and 45 (with up to 60: 32 and 15).
// The walk of seed 11 at 13 m/s is as before, about 45 and 21: not looked into.
// Tried and not kept: 2, 3 and 4 times the substeps that the collider needs. Nothing that could be told from what differs
// between two runs.
// Tried and not kept: out of a collider, the limit of how far a particle of the cloth comes in a substep applied only to the
// part of the overlap that was there when the substep began, and not to what the other particles pushed in. The same numbers.

// As with the gizmo: a box of a meter pushed into the hanging cloth and back, along Z and a little up, then left under it.
// The parameter: how fast, in meters per second, at the most.
class DISABLED_ClothThroughItselfPushed : public DISABLED_ClothThroughItself, public testing::WithParamInterface<float> {};

TEST_P(DISABLED_ClothThroughItselfPushed, ABoxPushedIntoIt) {
    MakeFloor();
    const auto box{MakeBoxCollider(Transform{{0.2f, 1.2f, -3.f}}, glm::vec3{0.5f})};
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    const auto speed{GetParam()};
    const auto name{std::format("box at {:.0f}", speed)};
    // How deep in the box the particle that is the deepest is, at the most and at the end.
    auto deepest{0.f};
    auto deepestAtEnd{0.f};
    auto insideAtEnd{0};
    RunScene(name.c_str(), cloth, 480, [&](const int frame) {
        if (frame > 0) {
            const auto center{TransformUtils::ComputeWorldTransform(Gpu.Registry, box).Position};
            insideAtEnd = 0;
            deepestAtEnd = 0.f;
            for (const auto particle : GpuParticlesOf(cloth)) {
                const auto beyond{glm::abs(particle - center) - glm::vec3{0.5f}};
                const auto depth{-std::max({beyond.x, beyond.y, beyond.z})};
                if (depth > 0.005f) {
                    ++insideAtEnd;
                    deepestAtEnd = std::max(deepestAtEnd, depth);
                }
            }
            deepest = std::max(deepest, deepestAtEnd);
        }
        // After looking at where the last step left them: the box is where it was in it.
        if (frame >= 120 && frame < 360) {
            const auto seconds{static_cast<float>(frame - 120) / 60.f};
            // 3 m each way: as many swings a second as give that speed.
            Move(box, Transform{{0.2f, 1.2f + 0.3f * std::sin(seconds * speed / 3.f), -3.f + 3.f * (1.f - std::cos(seconds * speed / 3.f))}});
        }
    });
    std::printf("%-12s GPU: deepest in the box %.2f m | at the end %d particles in it, the deepest %.2f m\n", name.c_str(), deepest, insideAtEnd, deepestAtEnd);
}

INSTANTIATE_TEST_SUITE_P(Speeds, DISABLED_ClothThroughItselfPushed, testing::Values(2.f, 5.f, 10.f, 20.f, 40.f));

// The same box brought into the hanging cloth from behind and from below, and left there: the cloth ends up over its edge.
TEST_P(DISABLED_ClothThroughItselfPushed, ABoxBroughtUnderItAndLeftThere) {
    MakeFloor();
    constexpr glm::vec3 from{0.2f, 0.6f, -3.f};
    constexpr glm::vec3 to{0.2f, 1.6f, -0.3f};
    const auto box{MakeBoxCollider(Transform{from}, glm::vec3{0.5f})};
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    const auto speed{GetParam()};
    const auto name{std::format("left at {:.0f}", speed)};
    auto deepest{0.f};
    auto deepestAtEnd{0.f};
    auto insideAtEnd{0};
    RunScene(name.c_str(), cloth, 480, [&](const int frame) {
        if (frame > 0) {
            const auto center{TransformUtils::ComputeWorldTransform(Gpu.Registry, box).Position};
            insideAtEnd = 0;
            deepestAtEnd = 0.f;
            for (const auto particle : GpuParticlesOf(cloth)) {
                const auto beyond{glm::abs(particle - center) - glm::vec3{0.5f}};
                const auto depth{-std::max({beyond.x, beyond.y, beyond.z})};
                if (depth > 0.005f) {
                    ++insideAtEnd;
                    deepestAtEnd = std::max(deepestAtEnd, depth);
                }
            }
            deepest = std::max(deepest, deepestAtEnd);
        }
        if (frame >= 120) {
            const auto travelled{std::min(speed * static_cast<float>(frame - 120) / 60.f / glm::distance(from, to), 1.f)};
            Move(box, Transform{glm::mix(from, to, travelled)});
        }
    });
    std::printf("%-12s GPU: deepest in the box %.2f m | at the end %d particles in it, the deepest %.2f m\n", name.c_str(), deepest, insideAtEnd, deepestAtEnd);
}

// As a hand on the gizmo: the box goes from a place to another around and through the hanging cloth, a new one every few frames,
// for 5 seconds, and is then left where it is. The parameter: how many frames it takes from a place to the next.
TEST_P(DISABLED_ClothThroughItselfPushed, ABoxMovedAroundInIt) {
    MakeFloor();
    const auto box{MakeBoxCollider(Transform{{0.2f, 1.f, -2.f}}, glm::vec3{0.5f})};
    const auto cloth{MakeCloth(Transform{{0.f, 2.5f, 0.f}}, Cloth{})};
    const auto frames{std::max(static_cast<int>(60.f / GetParam()), 1)};
    const auto name{std::format("around /{}", frames)};
    std::mt19937 random{11};
    std::uniform_real_distribution<float> side{-1.f, 1.f};
    glm::vec3 from{0.2f, 1.f, -2.f};
    auto to{from};
    auto deepest{0.f};
    auto deepestAtEnd{0.f};
    auto insideAtEnd{0};
    auto fastest{0.f};
    RunScene(name.c_str(), cloth, 600, [&](const int frame) {
        if (frame > 0) {
            const auto center{TransformUtils::ComputeWorldTransform(Gpu.Registry, box).Position};
            insideAtEnd = 0;
            deepestAtEnd = 0.f;
            for (const auto particle : GpuParticlesOf(cloth)) {
                const auto beyond{glm::abs(particle - center) - glm::vec3{0.5f}};
                const auto depth{-std::max({beyond.x, beyond.y, beyond.z})};
                if (depth > 0.005f) {
                    ++insideAtEnd;
                    deepestAtEnd = std::max(deepestAtEnd, depth);
                }
            }
            deepest = std::max(deepest, deepestAtEnd);
        }
        if (frame >= 120 && frame < 420) {
            if ((frame - 120) % frames == 0) {
                from = to;
                to = {0.8f * side(random), 1.5f + 0.9f * side(random), 1.2f * side(random)};
                fastest = std::max(fastest, glm::distance(from, to) / (static_cast<float>(frames) / 60.f));
            }
            Move(box, Transform{glm::mix(from, to, static_cast<float>((frame - 120) % frames + 1) / static_cast<float>(frames))});
        }
    });
    std::printf("%-12s GPU: up to %.0f m/s | deepest in the box %.2f m | at the end %d particles in it, the deepest %.2f m\n", name.c_str(), fastest, deepest,
                insideAtEnd, deepestAtEnd);
}
