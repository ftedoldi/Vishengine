// The loose particles: a copy of a sphere for each, where the physics says that it is.

#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"

#include "AssetStores/AssetLibrary.h"
#include "Components/BoundingBox.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Coordinates/Transform.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Paths.h"
#include "Resources/DrawnParticles.h"
#include "Resources/FrameTime.h"
#include "Resources/MeshCopies.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/PhysicsState.h"
#include "Systems/LooseParticleSystem.h"
#include "Systems/PhysicsEffectsSystem.h"
#include "Systems/PhysicsSystem.h"

#include <entt/entt.hpp>

#include <memory>

namespace {

class LooseParticleSystemTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Assets = std::make_unique<AssetLibrary>(Registry, Device());
        System = std::make_unique<LooseParticleSystem>(Assets->Meshes, Assets->Materials);
        Physics = std::make_unique<PhysicsSystem>(Registry);
        Solver = std::make_unique<GpuParticleSolver>(Device(), Paths::GetSpirvDirectory());
        Effects = std::make_unique<PhysicsEffectsSystem>(Registry, *Solver);
    }

    entt::entity Make(const LooseParticles& particles, const Transform& transform = Transform{}, const bool isEffect = false) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        PhysicsFactory::AddLooseParticles(Registry, entity, particles);
        if (isEffect) {
            Registry.emplace<PhysicsEffectTag>(entity);
        }
        return entity;
    }

    void Frame() {
        Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = 1.f / 60.f, .FixedSteps = 1, .FixedStepSeconds = 1.f / 60.f, .FixedStepAlpha = 1.f});
        Physics->Update(Registry);
        Effects->Update(Registry);
        System->Update(Registry);
    }

    entt::registry Registry{};
    PhysicsSettings& Settings{Registry.ctx().emplace<PhysicsSettings>()};
    PhysicsState& State{Registry.ctx().emplace<PhysicsState>()};
    PhysicsColliders& Colliders{Registry.ctx().emplace<PhysicsColliders>()};
    DrawnParticles& Drawn{Registry.ctx().emplace<DrawnParticles>()};
    PhysicsEffectsState& EffectsState{Registry.ctx().emplace<PhysicsEffectsState>()};
    MeshCopies& Copies{Registry.ctx().emplace<MeshCopies>()};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<LooseParticleSystem> System{};
    std::unique_ptr<PhysicsSystem> Physics{};
    std::unique_ptr<GpuParticleSolver> Solver{};
    std::unique_ptr<PhysicsEffectsSystem> Effects{};
};

}

TEST_F(LooseParticleSystemTest, EachParticleIsACopyAsLargeAsIt) {
    // A rope before them: its particles are not copies.
    const auto rope{Registry.create()};
    PhysicsFactory::AddRope(Registry, rope, {.Segments = 10});
    const auto particles{Make({.Counts = {2, 3, 4}, .Radius = 0.07f}, Transform{{1.f, 5.f, 0.f}})};
    Frame();

    ASSERT_EQ(Copies.Groups.size(), 1u);
    EXPECT_TRUE(Copies.GroupsOnGpu.empty());
    const auto& group{Copies.Groups.front()};
    EXPECT_EQ(group.Owner, particles);
    EXPECT_FLOAT_EQ(group.Scale, 0.07f);
    ASSERT_EQ(group.Count, 24u);
    const auto& positions{Physics->GetSolver().GetPositions()};
    const auto first{Registry.get<ParticleBody>(particles).Particles.First};
    for (uint32_t i{0}; i < group.Count; ++i) {
        EXPECT_EQ(Copies.Places[group.First + i], positions[first + i]);
    }
    // The sphere is of radius 1.
    const auto* const sphere{Assets->Meshes.Get(group.Shape)};
    ASSERT_NE(sphere, nullptr);
    EXPECT_VEC3_NEAR(sphere->Bounds.Max, glm::vec3(1.f), 1e-5f);
    EXPECT_NE(Assets->Materials.Get(group.Look), nullptr);
}

TEST_F(LooseParticleSystemTest, TheBoxOfTheEntityHoldsTheParticles) {
    // Its scale changes nothing of the particles, which are in meters; the box is in its space.
    const auto particles{Make({.Counts = {3, 1, 1}, .Radius = 0.1f}, Transform{{1.f, 5.f, 0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, {2.f, 1.f, 4.f}})};
    Registry.ctx().insert_or_assign(FrameTime{});
    Physics->Update(Registry);
    System->Update(Registry);
    const auto& box{Registry.get<BoundingBox>(particles).Box};
    // The centers are 2.2 times the radius apart.
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(0.16f, 0.1f, 0.025f), 1e-5f);
    EXPECT_VEC3_NEAR(box.Min, glm::vec3(-0.16f, -0.1f, -0.025f), 1e-5f);
}

TEST_F(LooseParticleSystemTest, TheCopiesOfAnEffectAreFoundOnTheGpu) {
    const auto simulated{Make({.Counts = {2, 2, 2}})};
    const auto first{Make({.Counts = {3, 3, 3}}, Transform{}, true)};
    const auto second{Make({.Counts = {4, 1, 1}, .Radius = 0.02f}, Transform{}, true)};
    Settings.Origin = {10.f, 0.f, 0.f};
    Frame();

    ASSERT_EQ(Copies.Groups.size(), 1u);
    EXPECT_EQ(Copies.Groups.front().Owner, simulated);
    ASSERT_EQ(Copies.GroupsOnGpu.size(), 2u);
    for (const auto& group : Copies.GroupsOnGpu) {
        ASSERT_TRUE(group.Owner == first || group.Owner == second);
        const auto& body{Registry.get<EffectBody>(group.Owner)};
        EXPECT_EQ(group.First, body.Particles.First);
        EXPECT_EQ(group.Count, body.Particles.Count);
        EXPECT_FLOAT_EQ(group.Scale, Registry.get<LooseParticles>(group.Owner).Radius);
    }
    EXPECT_EQ(Copies.PlacesOnGpu.Positions, &Solver->GetPositionBuffer());
    EXPECT_EQ(Copies.PlacesOnGpu.PreviousPositions, &Solver->GetPreviousPositionBuffer());
    EXPECT_EQ(Copies.PlacesOnGpu.Origin, Settings.Origin);
}

TEST_F(LooseParticleSystemTest, TheMoreTheParticlesTheSimplerTheSphere) {
    const auto trianglesOf{[&](const glm::uvec3 counts) {
        const auto entity{Make({.Counts = counts, .Radius = 0.01f})};
        Registry.ctx().insert_or_assign(FrameTime{});
        Physics->Update(Registry);
        System->Update(Registry);
        const auto triangles{Assets->Meshes.Get(Copies.Groups.front().Shape)->IndexCount / 3};
        Registry.destroy(entity);
        return triangles;
    }};
    const auto ofFew{trianglesOf({2, 2, 2})};
    const auto ofSome{trianglesOf({20, 20, 20})};
    const auto ofMany{trianglesOf({30, 30, 30})};
    EXPECT_GT(ofFew, ofSome);
    EXPECT_GT(ofSome, ofMany);
    // Made once, for every object.
    EXPECT_EQ(trianglesOf({3, 3, 3}), ofFew);
    EXPECT_EQ(Assets->Meshes.GetCount(), 3u);
    EXPECT_EQ(Assets->Materials.GetCount(), 1u);
}

TEST_F(LooseParticleSystemTest, TheListIsWrittenFromScratch) {
    const auto particles{Make({.Counts = {2, 2, 2}})};
    const auto effect{Make({.Counts = {2, 2, 2}}, Transform{}, true)};
    Frame();
    Frame();
    EXPECT_EQ(Copies.Groups.size(), 1u);
    EXPECT_EQ(Copies.GroupsOnGpu.size(), 1u);

    // Gone after the physics: what it left is still there for a frame.
    Registry.destroy(particles);
    Registry.remove<LooseParticles>(effect);
    System->Update(Registry);
    EXPECT_TRUE(Copies.Groups.empty());
    EXPECT_TRUE(Copies.GroupsOnGpu.empty());

    Registry.ctx().erase<MeshCopies>();
    Frame();
}
