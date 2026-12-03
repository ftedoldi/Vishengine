// The physics in the scene with the solver on the GPU: the objects are simulated there, and drawn as the ones of the same scene
// that the system simulates on the CPU, which is tested against the physics (PhysicsSystemTests). Not what several particles
// do when they touch each other, which the two solvers do in different ways: see GpuParticleSolver.

#include "Support/GlmTesting.h"
#include "Support/OpenGLTest.h"

#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/ParticleBody.h"
#include "Components/Physics/Rope.h"
#include "Core/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Physics/GpuParticleSolver.h"
#include "Platform/Paths.h"
#include "Resources/ClothShapes.h"
#include "Resources/DebugLines.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsSettings.h"
#include "Systems/PhysicsSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <memory>
#include <span>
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

// A scene, and the system that simulates it.
struct World {
    entt::registry Registry{};
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>(PhysicsSettings{.DrawDebugLines = true})};
    DebugLines& Debug{Registry.ctx().emplace<DebugLines>()};
    ClothShapes& Shapes{Registry.ctx().emplace<ClothShapes>()};

    // After the registry it is connected to: destroyed before.
    std::unique_ptr<PhysicsSystem> System{};
};

class GpuPhysicsSystemTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        GpuSolver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        Gpu.System = std::make_unique<PhysicsSystem>(Gpu.Registry, GpuSolver.get());
        Cpu.System = std::make_unique<PhysicsSystem>(Cpu.Registry);
    }

    // The same entity in the two scenes: made in the same order, they have the same name.
    template<typename Make>
    entt::entity InBoth(const Make& make) {
        const auto entity{make(Gpu.Registry)};
        EXPECT_EQ(make(Cpu.Registry), entity);
        return entity;
    }

    entt::entity MakeRope(const glm::vec3 position, const Rope& rope = {.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.f}) {
        return InBoth([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, Transform{position});
            PhysicsFactory::AddRope(registry, entity, rope);
            return entity;
        });
    }

    entt::entity MakeCloth(const Transform& transform, const Cloth& cloth) {
        return InBoth([&](entt::registry& registry) {
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, transform);
            PhysicsFactory::AddCloth(registry, entity, cloth);
            return entity;
        });
    }

    entt::entity MakeLooseParticles(const glm::vec3 position, const LooseParticles& particles = {.Counts = {3, 3, 3}, .Radius = 0.1f, .Mass = 0.1f}) {
        return InBoth([&](entt::registry& registry) {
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
            PhysicsFactory::AddBoxCollider(registry, entity, {.HalfSize = halfSize});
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

    // A frame of the two scenes with these steps. alpha: how far from the step before the last to the last one they are drawn.
    void Frame(const uint32_t steps = 1, const float alpha = 1.f) {
        for (auto* const world : {&Gpu, &Cpu}) {
            world->Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = Step, .FixedSteps = steps, .FixedStepSeconds = Step, .FixedStepAlpha = alpha});
            world->Debug.Lines.clear();
            world->System->Update(world->Registry);
        }
    }

    void Run(const int frames) {
        for (int i{0}; i < frames; ++i) {
            Frame();
        }
    }

    // How far the line of the scene on the GPU that is the furthest from the one of the scene on the CPU is from it.
    float LargestLineDifference() {
        const auto& lines{Gpu.Debug.Lines};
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

    // Where the particles of the cloths of a scene are drawn, one cloth after the other. The ones that are on the GPU are read from
    // the buffers that ClothShapes names.
    static std::vector<glm::vec3> DrawnClothParticles(const ClothShapes& shapes) {
        auto positions{shapes.Positions};
        for (const auto& [_, first, count] : shapes.GpuShapes) {
            std::vector<glm::vec4> now(count);
            std::vector<glm::vec4> before(count);
            const auto offset{static_cast<GLintptr>(first * sizeof(glm::vec4))};
            const auto size{static_cast<GLsizeiptr>(count * sizeof(glm::vec4))};
            glGetNamedBufferSubData(shapes.GpuPositionBuffer, offset, size, now.data());
            glGetNamedBufferSubData(shapes.GpuPreviousPositionBuffer, offset, size, before.data());
            for (uint32_t i{0}; i < count; ++i) {
                positions.push_back(glm::mix(glm::vec3{before[i]}, glm::vec3{now[i]}, shapes.GpuAlpha) + shapes.GpuOrigin);
            }
        }
        return positions;
    }

    // The same as for the lines, of the particles of the cloths as they are drawn.
    float LargestShapeDifference() {
        const auto positions{DrawnClothParticles(Gpu.Shapes)};
        const auto& expected{Cpu.Shapes};
        EXPECT_FALSE(expected.Positions.empty());
        // The same cloths in the same order: all on the GPU in a scene, all on the CPU in the other.
        EXPECT_TRUE(Gpu.Shapes.Shapes.empty());
        EXPECT_EQ(Gpu.Shapes.GpuShapes.size(), expected.Shapes.size());
        for (auto i{0uz}; i < std::min(Gpu.Shapes.GpuShapes.size(), expected.Shapes.size()); ++i) {
            EXPECT_EQ(Gpu.Shapes.GpuShapes[i].Entity, expected.Shapes[i].Entity);
            EXPECT_EQ(Gpu.Shapes.GpuShapes[i].Count, expected.Shapes[i].Count);
        }
        EXPECT_EQ(positions.size(), expected.Positions.size());
        auto largest{0.f};
        for (auto i{0uz}; i < std::min(positions.size(), expected.Positions.size()); ++i) {
            const auto difference{glm::distance(positions[i], expected.Positions[i])};
            largest = difference <= largest ? largest : difference;
        }
        return largest;
    }

    ParticleRange GpuRangeOf(const entt::entity entity) { return Gpu.Registry.get<ParticleBody>(entity).Particles; }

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

    // The scene whose ropes and cloths are on the GPU.
    World Gpu{};

    // The same scene, all on the CPU: what the other is compared with.
    World Cpu{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// Who simulates what
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuPhysicsSystemTest, AllTheObjectsAreOnTheGpu) {
    const auto rope{MakeRope({0.f, 0.f, 0.f})};
    const auto cloth{MakeCloth(Transform{{5.f, 0.f, 0.f}}, SmallCloth)};
    const auto block{MakeLooseParticles({10.f, 0.f, 0.f})};
    Frame(0);

    for (const auto entity : {rope, cloth, block}) {
        ASSERT_TRUE(Gpu.Registry.get<ParticleBody>(entity).IsOnGpu);
    }
    // One after the other in the same solver: what is in two does not touch.
    EXPECT_EQ(GpuRangeOf(rope).First, 0u);
    EXPECT_EQ(GpuRangeOf(cloth).First, 5u);
    EXPECT_EQ(GpuRangeOf(block).First, 5u + 81u);
    EXPECT_VEC3_NEAR(GpuSolver->ReadPositions()[5 + 4], glm::vec3(5.f, 0.f, 0.f), 1e-6f);
    EXPECT_VEC3_NEAR(GpuSolver->ReadPositions()[5 + 81 + 13], glm::vec3(10.f, 0.f, 0.f), 1e-6f);
    EXPECT_EQ(Gpu.System->GetSolver().GetParticleCount(), 0u) << "nothing on the CPU";

    // Without a solver on the GPU, all on the CPU.
    for (const auto entity : {rope, cloth, block}) {
        EXPECT_FALSE(Cpu.Registry.get<ParticleBody>(entity).IsOnGpu);
    }
    EXPECT_EQ(Cpu.Registry.get<ParticleBody>(block).Particles.First, 5u + 81u);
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
        ASSERT_EQ(Gpu.Debug.Lines.size(), 8u);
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
        EXPECT_VEC3_NEAR(Gpu.Debug.Lines.front().Start, position, 1e-5f) << "frame " << i;
        largest = std::max(largest, LargestLineDifference());
    }
    Run(60);
    EXPECT_LT(std::max(largest, LargestLineDifference()), Near);
    EXPECT_LE(glm::distance(GpuParticlesOf(rope).back(), glm::vec3(0.f, 5.f, 0.f)), 2.01f) << "it hangs from there";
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
        ASSERT_EQ(Gpu.Shapes.GpuShapes.size(), 2u) << "only the cloths";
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
    const auto drawn{DrawnClothParticles(Gpu.Shapes).front()};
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
    const auto lines{Gpu.Debug.Lines};
    const auto positions{DrawnClothParticles(Gpu.Shapes)};

    ChangeSettings([](PhysicsSettings& settings) { settings.Origin = {3.f, -40.f, 2.f}; });
    Frame(0, 0.5f);
    ASSERT_EQ(Gpu.Debug.Lines.size(), lines.size());
    for (auto i{0uz}; i < lines.size(); ++i) {
        EXPECT_VEC3_NEAR(Gpu.Debug.Lines[i].End, lines[i].End, 1e-5f) << "line " << i;
    }
    const auto afterTheMove{DrawnClothParticles(Gpu.Shapes)};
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
    ASSERT_EQ(Gpu.Debug.Lines.size(), 4u) << "only the lines of the new one";
    EXPECT_VEC3_NEAR(Gpu.Debug.Lines.front().Start, glm::vec3(10.f, 0.f, 0.f), 1e-5f);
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

TEST_F(GpuPhysicsSystemTest, TheAnchorsOfAClothThatIsGoneHoldNothing) {
    auto pinned{SmallCloth};
    pinned.Pins = ClothPins::Edge;
    const auto cloth{MakeCloth(Transform{}, pinned)};
    Run(2);
    const auto places{GpuRangeOf(cloth)};
    // Its entity stays where it is, without the cloth.
    for (auto* const world : {&Gpu, &Cpu}) {
        world->Registry.remove<Cloth, ParticleBody>(cloth);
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

TEST_F(GpuPhysicsSystemTest, TheShapesSayWhereTheParticlesOfTheClothsAreOnTheGpu) {
    MakeRope({-5.f, 0.f, 0.f});
    const auto cloth{MakeCloth(Transform{{0.f, 3.f, 0.f}}, SmallCloth)};
    ChangeSettings([](PhysicsSettings& settings) { settings.Origin = {1.f, 2.f, 3.f}; });
    Frame(1, 0.25f);

    EXPECT_TRUE(Gpu.Shapes.Shapes.empty());
    EXPECT_TRUE(Gpu.Shapes.Positions.empty());
    ASSERT_EQ(Gpu.Shapes.GpuShapes.size(), 1u) << "only the cloths";
    EXPECT_EQ(Gpu.Shapes.GpuShapes[0].Entity, cloth);
    EXPECT_EQ(Gpu.Shapes.GpuShapes[0].First, 5u) << "after the rope";
    EXPECT_EQ(Gpu.Shapes.GpuShapes[0].Count, 81u);
    EXPECT_NE(Gpu.Shapes.GpuPositionBuffer, 0u);
    EXPECT_EQ(Gpu.Shapes.GpuPositionBuffer, GpuSolver->GetPositionBuffer());
    EXPECT_EQ(Gpu.Shapes.GpuPreviousPositionBuffer, GpuSolver->GetPreviousPositionBuffer());
    EXPECT_EQ(Gpu.Shapes.GpuAlpha, 0.25f);
    EXPECT_EQ(Gpu.Shapes.GpuOrigin, glm::vec3(1.f, 2.f, 3.f));
    EXPECT_LT(LargestShapeDifference(), Near);

    // Without a solver on the GPU there is nothing there.
    EXPECT_TRUE(Cpu.Shapes.GpuShapes.empty());
    EXPECT_EQ(Cpu.Shapes.GpuPositionBuffer, 0u);
    EXPECT_EQ(Cpu.Shapes.GpuPreviousPositionBuffer, 0u);
}

TEST_F(GpuPhysicsSystemTest, TheShapesOfTheClothsAreWrittenFromScratch) {
    const auto cloth{MakeCloth(Transform{}, SmallCloth)};
    Frame();
    Frame();
    EXPECT_EQ(Gpu.Shapes.GpuShapes.size(), 1u);

    Destroy(cloth);
    Frame(0);
    EXPECT_TRUE(Gpu.Shapes.GpuShapes.empty());
}

TEST_F(GpuPhysicsSystemTest, TheParticlesAreNotReadBackToDrawTheCloths) {
    ChangeSettings([](PhysicsSettings& settings) { settings.DrawDebugLines = false; });
    MakeRope({0.f, 0.f, 0.f});
    MakeCloth(Transform{{5.f, 3.f, 0.f}}, SmallCloth);
    Run(10);
    Frame(3);
    Frame(0);
    EXPECT_EQ(GpuSolver->GetReadCount(), 0u);
    EXPECT_LT(GpuSolver->ReadPositions()[4].y, -0.1f) << "simulated all the same";
}

TEST_F(GpuPhysicsSystemTest, TheDebugLinesReadTheParticlesBack) {
    MakeRope({0.f, 0.f, 0.f});
    Run(10);
    // In each frame, where they are and where they were before the last step.
    EXPECT_EQ(GpuSolver->GetReadCount(), 20u);

    // Nothing moved: nothing to read.
    Frame(0);
    EXPECT_EQ(GpuSolver->GetReadCount(), 20u);

    // However many steps the frame has.
    Frame(3);
    EXPECT_EQ(GpuSolver->GetReadCount(), 22u);
}

TEST_F(GpuPhysicsSystemTest, WhatStartsToBeDrawnIsDrawnBetweenTheLastTwoSteps) {
    ChangeSettings([](PhysicsSettings& settings) { settings.DrawDebugLines = false; });
    MakeRope({0.f, 0.f, 0.f});
    Run(30);

    // In a frame without steps too: where the particles were before the last step is kept on the GPU, whoever looks at them.
    ChangeSettings([](PhysicsSettings& settings) { settings.DrawDebugLines = true; });
    Frame(0, 0.5f);
    ASSERT_EQ(Gpu.Debug.Lines.size(), 4u);
    EXPECT_LT(LargestLineDifference(), Near);

    Frame(1, 0.25f);
    EXPECT_LT(LargestLineDifference(), Near);
}
