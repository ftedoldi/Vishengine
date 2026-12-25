// The meshes of a node as colliders of the particles, in the scene: PhysicsSystem reads their triangles from the store of the
// meshes, which is on the GPU, for its solver, and publishes them for the effects.

#include "Coordinates/Transform.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/MeshShapes.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/ParticleBody.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Platform/Paths.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Debug/Systems/PhysicsDebugSystem.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/PhysicsState.h"
#include "Systems/PhysicsEffectsSystem.h"
#include "Systems/PhysicsSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <memory>
#include <utility>

namespace {

constexpr float Step{1.f / 60.f};

// With balls that are effects, on the GPU, and with balls that are not, on the CPU.
class MeshColliders : public GpuTest, public testing::WithParamInterface<bool> {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Assets = std::make_unique<AssetLibrary>(Registry, Device());
        System = std::make_unique<PhysicsSystem>(Registry, &Assets->Meshes);
        if (GetParam()) {
            GpuSolver = std::make_unique<GpuParticleSolver>(Device(), Paths::GetSpirvDirectory());
            Effects = std::make_unique<PhysicsEffectsSystem>(Registry, *GpuSolver);
        }
    }

    // A node with a flat mesh of 2 m by 2, of 4 by 4 squares, that faces up; and with another one beside it, 3 m along X, when asked.
    entt::entity MakeGround(const Transform& transform, const bool hasTwoMeshes = false) {
        const auto look{Assets->Materials.FindOrAdd({.ColorDiffuse = glm::vec4{1.f}})};
        std::vector<MeshNodeFactory::MeshPart> parts{{.Mesh = Assets->Meshes.Add(MeshShapes::MakeGrid({1.f, 1.f}, {4, 4})), .Material = look}};
        if (hasTwoMeshes) {
            auto beside{MeshShapes::MakePlane({1.f, 1.f})};
            for (auto& vertex : beside.Vertices) {
                vertex.x += 3.f;
            }
            parts.push_back({.Mesh = Assets->Meshes.Add(std::move(beside)), .Material = look});
        }
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        MeshNodeFactory::AddMeshes(Registry, entity, Assets->Meshes, parts);
        return entity;
    }

    // A sphere of 10 cm.
    entt::entity MakeBall(const glm::vec3 position) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, Transform{position});
        PhysicsFactory::AddLooseParticles(Registry, entity, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f});
        if (Effects) {
            Registry.emplace<PhysicsEffectTag>(entity);
        }
        return entity;
    }

    glm::vec3 PositionOf(const entt::entity ball) {
        return GpuSolver ? GpuSolver->ReadPositions()[Registry.get<EffectBody>(ball).Particles.First]
                         : System->GetSolver().GetPositions()[Registry.get<ParticleBody>(ball).Particles.First];
    }

    void Run(const int frames) {
        for (int i{0}; i < frames; ++i) {
            Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = Step, .FixedSteps = 1, .FixedStepSeconds = Step, .FixedStepAlpha = 1.f});
            Lines.Lines.clear();
            System->Update(Registry);
            if (Effects) {
                Effects->Update(Registry);
            }
            PhysicsDebugSystem::Update(Registry);
        }
    }

    entt::registry Registry{};
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>()};
    DebugShowFlags& ShowFlags{Registry.ctx().emplace<DebugShowFlags>(DebugShowFlags{.PhysicsLines = true})};
    DebugLines& Lines{Registry.ctx().emplace<DebugLines>()};
    PhysicsState& State{Registry.ctx().emplace<PhysicsState>()};
    PhysicsColliders& Colliders{Registry.ctx().emplace<PhysicsColliders>()};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<PhysicsSystem> System{};
    std::unique_ptr<GpuParticleSolver> GpuSolver{};
    std::unique_ptr<PhysicsEffectsSystem> Effects{};
};

INSTANTIATE_TEST_SUITE_P(Solvers, MeshColliders, testing::Bool(), [](const auto& info) { return info.param ? "OnTheGpu" : "OnTheCpu"; });

}

TEST_P(MeshColliders, WhatFallsOnTheMeshOfAMeshColliderLiesOnItWhereItsEntityIsAndAsLargeAsItIs) {
    // Twice as large: 4 m by 4, a meter up and away.
    const auto ground{MakeGround(Transform{{3.f, 1.f, -2.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 2.f})};
    PhysicsFactory::AddMeshCollider(Registry, ground);
    // Over what its scale alone adds, and beyond that.
    const auto onIt{MakeBall({4.5f, 2.f, -2.f})};
    const auto past{MakeBall({5.5f, 2.f, -2.f})};
    Run(120);
    EXPECT_VEC3_NEAR(PositionOf(onIt), glm::vec3(4.5f, 1.1f, -2.f), 1e-3f);
    EXPECT_LT(PositionOf(past).y, -5.f);
}

TEST_P(MeshColliders, AMeshStopsNothingWithoutAMeshCollider) {
    const auto ground{MakeGround(Transform{{0.f, 1.f, 0.f}})};
    const auto ball{MakeBall({0.3f, 2.f, 0.2f})};
    Run(60);
    EXPECT_LT(PositionOf(ball).y, 0.f) << "through the mesh: it is only seen";

    // With one, what comes rests on it; and falls again when the collider goes.
    PhysicsFactory::AddMeshCollider(Registry, ground);
    const auto other{MakeBall({0.3f, 2.f, 0.2f})};
    Run(120);
    EXPECT_NEAR(PositionOf(other).y, 1.1f, 1e-3f);
    Registry.remove<MeshCollider>(ground);
    Run(60);
    EXPECT_LT(PositionOf(other).y, 0.f);
}

TEST_P(MeshColliders, AMeshColliderFollowsItsEntityAndCarriesWhatLiesOnIt) {
    const auto ground{MakeGround(Transform{{0.f, 1.f, 0.f}})};
    PhysicsFactory::AddMeshCollider(Registry, ground);
    const auto ball{MakeBall({0.f, 1.1f, 0.f})};
    Run(30);
    // Up at 1 m/s and around Y: the ball goes up with it.
    for (int frame{1}; frame <= 60; ++frame) {
        const Transform moved{{0.f, 1.f + Step * static_cast<float>(frame), 0.f}, glm::angleAxis(glm::radians(static_cast<float>(frame)), glm::vec3{0.f, 1.f, 0.f})};
        TransformUtils::SetRelativeTransform(Registry, ground, moved);
        Run(1);
    }
    EXPECT_NEAR(PositionOf(ball).y, 2.1f, 5e-3f);
}

TEST_P(MeshColliders, EachMeshOfANodeIsASurface) {
    const auto ground{MakeGround(Transform{{0.f, 1.f, 0.f}}, true)};
    PhysicsFactory::AddMeshCollider(Registry, ground);
    const auto onTheFirst{MakeBall({0.5f, 2.f, 0.f})};
    const auto onTheSecond{MakeBall({3.5f, 2.f, 0.f})};
    const auto between{MakeBall({1.5f, 2.f, 0.f})};
    Run(120);
    EXPECT_NEAR(PositionOf(onTheFirst).y, 1.1f, 1e-3f);
    EXPECT_NEAR(PositionOf(onTheSecond).y, 1.1f, 1e-3f);
    EXPECT_LT(PositionOf(between).y, 0.f) << "between the two";
}

TEST_P(MeshColliders, TheLinesOfAMeshColliderAreTheBoxOfItsTriangles) {
    const auto ground{MakeGround(Transform{{3.f, 1.f, -2.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 2.f})};
    PhysicsFactory::AddMeshCollider(Registry, ground);
    Run(1);
    // The twelve edges of a box that is flat: 4 m by 4 around its entity, at its height.
    ASSERT_EQ(Lines.Lines.size(), 12u);
    for (const auto& line : Lines.Lines) {
        for (const auto end : {line.Start, line.End}) {
            ASSERT_NEAR(std::abs(end.x - 3.f), 2.f, 1e-4f);
            ASSERT_NEAR(end.y, 1.f, 1e-4f);
            ASSERT_NEAR(std::abs(end.z + 2.f), 2.f, 1e-4f);
        }
    }
}

TEST_P(MeshColliders, TheNodesThatShareAMeshShareItsTriangles) {
    // Two nodes with the same mesh, each with its collider, at two heights.
    const auto look{Assets->Materials.FindOrAdd({.ColorDiffuse = glm::vec4{1.f}})};
    const auto shape{Assets->Meshes.Add(MeshShapes::MakePlane({1.f, 1.f}))};
    std::array<entt::entity, 2> balls{};
    for (int i{0}; i < 2; ++i) {
        const auto node{Registry.create()};
        TransformUtils::AddTransform(Registry, node, Transform{{10.f * static_cast<float>(i), static_cast<float>(i), 0.f}});
        MeshNodeFactory::AddMeshes(Registry, node, Assets->Meshes, std::array{MeshNodeFactory::MeshPart{.Mesh = shape, .Material = look}});
        PhysicsFactory::AddMeshCollider(Registry, node);
        balls[static_cast<std::size_t>(i)] = MakeBall({10.f * static_cast<float>(i), static_cast<float>(i) + 1.f, 0.f});
    }
    Run(120);
    EXPECT_NEAR(PositionOf(balls[0]).y, 0.1f, 1e-3f);
    EXPECT_NEAR(PositionOf(balls[1]).y, 1.1f, 1e-3f);
}
