// The meshes of a node as colliders of the particles, in the scene: PhysicsSystem reads their triangles from the store of the
// meshes, which is on the GPU, and gives them to its solver, the one on the GPU or the one on the CPU.

#include "Support/GlmTesting.h"
#include "Support/OpenGLTest.h"

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/MeshShapes.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/ParticleBody.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Platform/Paths.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Debug/Systems/PhysicsDebugSystem.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/PhysicsState.h"
#include "Systems/PhysicsSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <memory>
#include <utility>

namespace {

constexpr float Step{1.f / 60.f};

// With the solver on the GPU, and with the one on the CPU.
class MeshColliders : public OpenGLTest, public testing::WithParamInterface<bool> {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        Assets = std::make_unique<AssetLibrary>(Registry);
        if (GetParam()) {
            GpuSolver = std::make_unique<GpuParticleSolver>(Paths::GetShadersDirectory());
        }
        System = std::make_unique<PhysicsSystem>(Registry, GpuSolver.get(), &Assets->Meshes);
    }

    // A node with a flat mesh of 2 m by 2, of 4 by 4 squares, that faces up; and with another one beside it, 3 m along X, when asked.
    entt::entity MakeGround(const Transform& transform, const bool hasTwoMeshes = false) {
        const auto look{Assets->Materials.FindOrAdd({.ColorDiffuse = glm::vec4{1.f}})};
        std::vector<MeshNodeFactory::MeshPart> parts{{.Shape = Assets->Meshes.Add(MeshShapes::MakeGrid({1.f, 1.f}, {4, 4})), .Look = look}};
        if (hasTwoMeshes) {
            auto beside{MeshShapes::MakePlane({1.f, 1.f})};
            for (auto& vertex : beside.Vertices) {
                vertex.x += 3.f;
            }
            parts.push_back({.Shape = Assets->Meshes.Add(std::move(beside)), .Look = look});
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
        // On the GPU when the system has one.
        PhysicsFactory::AddLooseParticles(Registry, entity, {.Counts = {1, 1, 1}, .Radius = 0.1f, .Mass = 1.f, .IsOnGpu = true});
        return entity;
    }

    glm::vec3 PositionOf(const entt::entity ball) {
        const auto first{Registry.get<ParticleBody>(ball).Particles.First};
        return GpuSolver ? GpuSolver->ReadPositions()[first] : System->GetSolver().GetPositions()[first];
    }

    void Run(const int frames) {
        for (int i{0}; i < frames; ++i) {
            Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = Step, .FixedSteps = 1, .FixedStepSeconds = Step, .FixedStepAlpha = 1.f});
            Lines.Lines.clear();
            System->Update(Registry);
            PhysicsDebugSystem::Update(Registry);
        }
    }

    entt::registry Registry{};
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>()};
    DebugShowFlags& ShowFlags{Registry.ctx().emplace<DebugShowFlags>(DebugShowFlags{.PhysicsLines = true})};
    DebugLines& Lines{Registry.ctx().emplace<DebugLines>()};
    PhysicsState& State{Registry.ctx().emplace<PhysicsState>()};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<GpuParticleSolver> GpuSolver{};
    std::unique_ptr<PhysicsSystem> System{};
};

INSTANTIATE_TEST_SUITE_P(Solvers, MeshColliders, testing::Bool(), [](const auto& info) { return info.param ? "OnTheGpu" : "OnTheCpu"; });

}

TEST_P(MeshColliders, WhatFallsOnTheMeshOfAMeshColliderLiesOnItWhereItsEntityIsAndAsLargeAsItIs) {
    if (!HasOpenGL()) { return; }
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
    if (!HasOpenGL()) { return; }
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
    if (!HasOpenGL()) { return; }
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
    if (!HasOpenGL()) { return; }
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
    if (!HasOpenGL()) { return; }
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
    if (!HasOpenGL()) { return; }
    // Two nodes with the same mesh, each with its collider, at two heights.
    const auto look{Assets->Materials.FindOrAdd({.ColorDiffuse = glm::vec4{1.f}})};
    const auto shape{Assets->Meshes.Add(MeshShapes::MakePlane({1.f, 1.f}))};
    std::array<entt::entity, 2> balls{};
    for (int i{0}; i < 2; ++i) {
        const auto node{Registry.create()};
        TransformUtils::AddTransform(Registry, node, Transform{{10.f * static_cast<float>(i), static_cast<float>(i), 0.f}});
        MeshNodeFactory::AddMeshes(Registry, node, Assets->Meshes, std::array{MeshNodeFactory::MeshPart{.Shape = shape, .Look = look}});
        PhysicsFactory::AddMeshCollider(Registry, node);
        balls[static_cast<std::size_t>(i)] = MakeBall({10.f * static_cast<float>(i), static_cast<float>(i) + 1.f, 0.f});
    }
    Run(120);
    EXPECT_NEAR(PositionOf(balls[0]).y, 0.1f, 1e-3f);
    EXPECT_NEAR(PositionOf(balls[1]).y, 1.1f, 1e-3f);
}
