// The box that the user picks a physics object with: it follows the colliders of the entity.

#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Components/BoundingBox.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Raycaster.h"
#include "Core/Reflection/RegistryBindings.h"
#include "DataStructures/Box.h"
#include "DataStructures/Octree.h"
#include "Systems/SpatialSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <gtest/gtest.h>

namespace {

const Box& BoxOf(const entt::registry& registry, const entt::entity entity) {
    return registry.get<BoundingBox>(entity).Box;
}

}

TEST(PhysicsFactory, TheBoxFollowsTheColliderThatChanges) {
    entt::registry registry{};
    const auto entity{registry.create()};
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 0.5f});
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3{0.5f}, 0.f);
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 3.f});
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Min, glm::vec3{-3.f}, 0.f);
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3{3.f}, 0.f);
    // Smaller too.
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 0.25f});
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3{0.25f}, 0.f);
}

TEST(PhysicsFactory, TheBoxHoldsAllTheColliders) {
    entt::registry registry{};
    const auto entity{registry.create()};
    PhysicsFactory::AddBoxCollider(registry, entity, {.HalfExtents = {2.f, 0.1f, 0.1f}});
    PhysicsFactory::AddCapsuleCollider(registry, entity, {.Radius = 0.25f, .HalfHeight = 1.f});
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 0.5f});
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Min, glm::vec3(-2.f, -1.25f, -0.5f), 0.f);
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3(2.f, 1.25f, 0.5f), 0.f);
}

TEST(PhysicsFactory, TheBoxHoldsTheCollidersThatAreLeft) {
    entt::registry registry{};
    const auto entity{registry.create()};
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 3.f});
    PhysicsFactory::AddBoxCollider(registry, entity, {.HalfExtents = glm::vec3{2.f}});
    PhysicsFactory::AddCapsuleCollider(registry, entity, {.Radius = 0.5f, .HalfHeight = 0.5f});
    PhysicsFactory::RemoveSphereCollider(registry, entity);
    EXPECT_FALSE(registry.all_of<SphereCollider>(entity));
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3{2.f}, 0.f);
    PhysicsFactory::RemoveBoxCollider(registry, entity);
    EXPECT_FALSE(registry.all_of<BoxCollider>(entity));
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3(0.5f, 1.f, 0.5f), 0.f);
    // Nothing is left: still something to click on.
    PhysicsFactory::RemoveCapsuleCollider(registry, entity);
    EXPECT_FALSE(registry.all_of<CapsuleCollider>(entity));
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Min, glm::vec3{-0.1f}, 0.f);
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3{0.1f}, 0.f);
}

TEST(PhysicsFactory, ATinyColliderLeavesARopeEasyToPick) {
    entt::registry registry{};
    const auto entity{registry.create()};
    PhysicsFactory::AddRope(registry, entity);
    const auto alone{BoxOf(registry, entity)};
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 0.01f});
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, alone.Max, 0.f);
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 2.f});
    EXPECT_VEC3_NEAR(BoxOf(registry, entity).Max, glm::vec3{2.f}, 0.f);
}

TEST(PhysicsFactory, AMeshNodeKeepsTheBoxOfItsMeshes) {
    entt::registry registry{};
    const auto node{SceneTesting::MakeBoxNode(registry, glm::vec3{0.f}, 4.f)};
    static_cast<void>(SceneTesting::AddMeshEntity(registry, node));
    PhysicsFactory::AddSphereCollider(registry, node, {.Radius = 0.5f});
    EXPECT_VEC3_NEAR(BoxOf(registry, node).Max, glm::vec3{4.f}, 0.f);
    PhysicsFactory::RemoveSphereCollider(registry, node);
    EXPECT_VEC3_NEAR(BoxOf(registry, node).Max, glm::vec3{4.f}, 0.f);
}

TEST(PhysicsFactory, AColliderThatGrowsOrGoesIsFoundWhereItIsNow) {
    entt::registry registry{};
    const auto entity{registry.create()};
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 0.5f});
    const auto& tree{registry.ctx().emplace<Octree>()};
    TransformSystem transforms{};
    SpatialSystem spatial{};
    transforms.Init(registry);
    RegistryBindings::ConnectOctree(registry);
    SpatialSystem::Init(registry);

    // It passes 2 m from the center.
    const Ray ray{.Origin = {2.f, 10.f, 0.f}, .Direction = {0.f, -1.f, 0.f}, .MaxDistance = 20.f};
    EXPECT_FALSE(tree.Raycast(ray, registry));
    PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 3.f});
    transforms.Update(registry);
    spatial.Update(registry);
    const auto hit{tree.Raycast(ray, registry)};
    ASSERT_TRUE(hit);
    EXPECT_EQ(hit->Entity, entity);
    EXPECT_NEAR(hit->Distance, 7.f, 1e-4f);

    PhysicsFactory::RemoveSphereCollider(registry, entity);
    transforms.Update(registry);
    spatial.Update(registry);
    EXPECT_FALSE(tree.Raycast(ray, registry)) << "no longer there";
}
