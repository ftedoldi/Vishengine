#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/WorldBoundingBox.h"
#include "Core/LightFactory.h"
#include "Events/GameEvents.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <vector>

using SceneTesting::AddMeshEntity;
using SceneTesting::MakeBoxNode;
using SceneTesting::MakeNode;
using testing::IsEmpty;
using testing::UnorderedElementsAre;

namespace {

const glm::vec3 AxisY{0.f, 1.f, 0.f};

class TransformSystemTest : public testing::Test {
protected:
    void SetUp() override {
        Dispatcher.sink<GameEvents::TransformsUpdated>().connect<&TransformSystemTest::OnTransformsUpdated>(this);
    }

    void OnTransformsUpdated(const GameEvents::TransformsUpdated& event) {
        ++EventCount;
        Updated.insert(Updated.end(), event.Entities.begin(), event.Entities.end());
    }

    void Update() {
        Updated.clear();
        System.Update(Registry, Dispatcher);
    }

    void MoveTo(const entt::entity entity, const glm::vec3 position) {
        Registry.get<RelativeTransform>(entity).Value.Position = position;
        Registry.emplace_or_replace<TransformDirtyFlag>(entity);
    }

    const Transform& World(const entt::entity entity) { return Registry.get<WorldTransform>(entity).Value; }

    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
    TransformSystem System{};
    std::vector<entt::entity> Updated{};
    int EventCount{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// Init
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(TransformSystemTest, InitComputesTheWholeHierarchy) {
    const auto root{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}, glm::angleAxis(glm::radians(90.f), AxisY), 2.f})};
    const auto child{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}}, root)};
    const auto grandchild{MakeNode(Registry, Transform{{0.f, 1.f, 0.f}}, child)};

    System.Init(Registry);

    EXPECT_VEC3_NEAR(World(root).Position, glm::vec3(1.f, 0.f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(World(child).Position, glm::vec3(1.f, 0.f, -2.f), 1e-5f);
    EXPECT_VEC3_NEAR(World(grandchild).Position, glm::vec3(1.f, 2.f, -2.f), 1e-5f);
    EXPECT_FLOAT_EQ(World(grandchild).Scale, 2.f);
}

TEST_F(TransformSystemTest, InitGivesMeshEntitiesTheTransformOfTheirNode) {
    const auto node{MakeNode(Registry, Transform{{1.f, 2.f, 3.f}})};
    const auto meshA{AddMeshEntity(Registry, node)};
    const auto meshB{AddMeshEntity(Registry, node)};
    System.Init(Registry);
    EXPECT_TRANSFORM_NEAR(World(meshA), World(node), 0.f);
    EXPECT_TRANSFORM_NEAR(World(meshB), World(node), 0.f);
}

TEST_F(TransformSystemTest, InitComputesWorldBoundingBoxes) {
    const auto node{MakeBoxNode(Registry, {5.f, 0.f, 0.f}, 1.f)};
    System.Init(Registry);
    ASSERT_TRUE(Registry.all_of<WorldBoundingBox>(node));
    EXPECT_VEC3_NEAR(Registry.get<WorldBoundingBox>(node).Box.Min, glm::vec3(4.f, -1.f, -1.f), 1e-5f);
    EXPECT_VEC3_NEAR(Registry.get<WorldBoundingBox>(node).Box.Max, glm::vec3(6.f, 1.f, 1.f), 1e-5f);
}

TEST_F(TransformSystemTest, InitComputesViewTransforms) {
    const auto camera{SceneTesting::MakeActiveEditorCamera(Registry, {1.f, 2.f, 3.f})};
    System.Init(Registry);
    EXPECT_TRANSFORM_NEAR(Registry.get<ViewTransform>(camera).Value, World(camera).Invert(), 1e-5f);
    EXPECT_VEC3_NEAR(Registry.get<ViewTransform>(camera).Value.TransformPosition({1.f, 2.f, 3.f}), glm::vec3{0.f}, 1e-5f);
}

TEST_F(TransformSystemTest, InitTriggersNoEvents) {
    MakeNode(Registry);
    System.Init(Registry);
    EXPECT_THAT(Updated, IsEmpty());
}

// ---------------------------------------------------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(TransformSystemTest, UpdateAppliesDirtyTransforms) {
    const auto node{MakeNode(Registry)};
    Update();
    MoveTo(node, {7.f, 0.f, 0.f});
    Update();
    EXPECT_VEC3_NEAR(World(node).Position, glm::vec3(7.f, 0.f, 0.f), 1e-5f);
}

TEST_F(TransformSystemTest, ASingleEventIsTriggeredForAllTheChanges) {
    for (int i{0}; i < 100; ++i) {
        MakeNode(Registry);
    }
    Update();
    EXPECT_EQ(EventCount, 1);
    EXPECT_EQ(Updated.size(), 100u);
    Update();
    EXPECT_EQ(EventCount, 1) << "nothing changed";
}

TEST_F(TransformSystemTest, TransformsAreNotReordered) {
    // Systems that iterate thousands of transforms rely on their memory order.
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 50; ++i) {
        entities.push_back(MakeNode(Registry));
    }
    Update();
    for (const int i : {40, 3, 17}) {
        MoveTo(entities[static_cast<std::size_t>(i)], {1.f, 0.f, 0.f});
    }
    Update();
    const auto& storage{Registry.storage<RelativeTransform>()};
    for (std::size_t i{0}; i < entities.size(); ++i) {
        EXPECT_EQ(storage.index(entities[i]), i);
    }
}

TEST_F(TransformSystemTest, UpdateLeavesCleanEntitiesAlone) {
    const auto node{MakeNode(Registry)};
    Update();
    Registry.get<RelativeTransform>(node).Value.Position = {7.f, 0.f, 0.f};// not marked as dirty
    Update();
    EXPECT_VEC3_NEAR(World(node).Position, glm::vec3{0.f}, 0.f);
    EXPECT_THAT(Updated, IsEmpty());
}

TEST_F(TransformSystemTest, UpdateClearsTheDirtyFlags) {
    MakeNode(Registry);
    MakeNode(Registry);
    Update();
    EXPECT_TRUE(Registry.view<TransformDirtyFlag>().empty());
}

TEST_F(TransformSystemTest, MovingAParentMovesItsSubtree) {
    const auto root{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}}, root)};
    const auto grandchild{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}}, child)};
    const auto mesh{AddMeshEntity(Registry, grandchild)};
    Update();

    MoveTo(root, {0.f, 10.f, 0.f});
    Update();

    EXPECT_VEC3_NEAR(World(child).Position, glm::vec3(1.f, 10.f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(World(grandchild).Position, glm::vec3(2.f, 10.f, 0.f), 1e-5f);
    EXPECT_VEC3_NEAR(World(mesh).Position, glm::vec3(2.f, 10.f, 0.f), 1e-5f);
    EXPECT_THAT(Updated, UnorderedElementsAre(root, child, grandchild));
}

TEST_F(TransformSystemTest, ChangesOfMeshEntitiesAreNotified) {
    const auto root{MakeNode(Registry)};
    const auto mesh{AddMeshEntity(Registry, root)};
    const auto other{MakeNode(Registry)};
    AddMeshEntity(Registry, other);
    Update();
    struct Listener {
        std::vector<entt::entity> Entities{};
        void OnUpdate(entt::registry&, const entt::entity entity) { Entities.push_back(entity); }
    } listener{};
    Registry.on_update<WorldTransform>().connect<&Listener::OnUpdate>(listener);
    MoveTo(root, {1.f, 0.f, 0.f});
    Update();
    Update();
    Registry.on_update<WorldTransform>().disconnect(&listener);
    EXPECT_THAT(listener.Entities, UnorderedElementsAre(mesh)) << "once, and only the ones that moved";
}

TEST_F(TransformSystemTest, MovingAChildDoesNotTouchItsParentOrSiblings) {
    const auto root{MakeNode(Registry, Transform{{5.f, 0.f, 0.f}})};
    const auto child{MakeNode(Registry, Transform{}, root)};
    const auto sibling{MakeNode(Registry, Transform{}, root)};
    Update();

    MoveTo(child, {0.f, 1.f, 0.f});
    Update();

    EXPECT_VEC3_NEAR(World(child).Position, glm::vec3(5.f, 1.f, 0.f), 1e-5f) << "combined with the (clean) parent's world transform";
    EXPECT_VEC3_NEAR(World(sibling).Position, glm::vec3(5.f, 0.f, 0.f), 1e-5f);
    EXPECT_THAT(Updated, UnorderedElementsAre(child));
}

TEST_F(TransformSystemTest, DirtyAncestorAndDescendantAreUpdatedOnce) {
    const auto root{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, root)};
    const auto grandchild{MakeNode(Registry, Transform{}, child)};
    Update();

    // The entity in between is clean.
    MoveTo(grandchild, {0.f, 0.f, 3.f});
    MoveTo(root, {1.f, 0.f, 0.f});
    Update();

    EXPECT_VEC3_NEAR(World(grandchild).Position, glm::vec3(1.f, 0.f, 3.f), 1e-5f);
    EXPECT_THAT(Updated, UnorderedElementsAre(root, child, grandchild)) << "every entity exactly once";
}

TEST_F(TransformSystemTest, ChildrenCreatedBeforeTheirParentAreHandled) {
    const auto child{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}})};
    const auto parent{MakeNode(Registry, Transform{{0.f, 2.f, 0.f}})};
    Registry.get<Relationship>(child).Parent = parent;
    Registry.get<Relationship>(parent).Children.push_back(child);
    Update();
    EXPECT_VEC3_NEAR(World(child).Position, glm::vec3(1.f, 2.f, 0.f), 1e-5f);
    EXPECT_THAT(Updated, UnorderedElementsAre(child, parent));
}

TEST_F(TransformSystemTest, UpdateRefreshesWorldBoundingBoxes) {
    const auto node{MakeBoxNode(Registry, glm::vec3{0.f}, 1.f)};
    Update();
    MoveTo(node, {10.f, 0.f, 0.f});
    Update();
    EXPECT_VEC3_NEAR(Registry.get<WorldBoundingBox>(node).Box.GetCenter(), glm::vec3(10.f, 0.f, 0.f), 1e-5f);
}

TEST_F(TransformSystemTest, UpdateKeepsViewTransformsInSync) {
    const auto camera{SceneTesting::MakeActiveEditorCamera(Registry)};
    Update();
    MoveTo(camera, {0.f, 0.f, 8.f});
    Update();
    EXPECT_VEC3_NEAR(Registry.get<ViewTransform>(camera).Value.Position, glm::vec3(0.f, 0.f, -8.f), 1e-5f);
}

TEST_F(TransformSystemTest, ADeepHierarchyIsPropagated) {
    auto entity{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}})};
    const auto root{entity};
    for (int i{0}; i < 199; ++i) {
        entity = MakeNode(Registry, Transform{{1.f, 0.f, 0.f}}, entity);
    }
    Update();
    EXPECT_VEC3_NEAR(World(entity).Position, glm::vec3(200.f, 0.f, 0.f), 1e-3f);
    MoveTo(root, {0.f, 0.f, 0.f});
    Update();
    EXPECT_VEC3_NEAR(World(entity).Position, glm::vec3(199.f, 0.f, 0.f), 1e-3f);
    EXPECT_EQ(Updated.size(), 200u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Directional lights
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(TransformSystemTest, DirectionalLightStaysBehindTheActiveCamera) {
    SceneTesting::MakeActiveEditorCamera(Registry, {10.f, 20.f, 30.f});
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    Registry.get<DirectionalLight>(light).ShadowDistance = 50.f;

    Update();

    const auto direction{World(light).Rotation * glm::vec3{0.f, 0.f, -1.f}};
    EXPECT_VEC3_NEAR(World(light).Position, glm::vec3(10.f, 20.f, 30.f) - direction * 50.f, 1e-3f);
    EXPECT_TRANSFORM_NEAR(Registry.get<ViewTransform>(light).Value, World(light).Invert(), 1e-3f);
    // The camera sits on the axis of the light, ShadowDistance in front of it.
    EXPECT_VEC3_NEAR(Registry.get<ViewTransform>(light).Value.TransformPosition({10.f, 20.f, 30.f}), glm::vec3(0.f, 0.f, -50.f), 1e-3f);
}

TEST_F(TransformSystemTest, DirectionalLightFollowsTheCameraEvenIfNotDirty) {
    const auto camera{SceneTesting::MakeActiveEditorCamera(Registry)};
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    Update();
    const auto before{World(light).Position};

    MoveTo(camera, {100.f, 0.f, 0.f});
    Update();

    EXPECT_VEC3_NEAR(World(light).Position - before, glm::vec3(100.f, 0.f, 0.f), 1e-3f);
}

TEST_F(TransformSystemTest, DirectionalLightKeepsItsRotation) {
    SceneTesting::MakeActiveEditorCamera(Registry);
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    const auto rotation{World(light).Rotation};
    Update();
    Update();
    EXPECT_ROTATION_NEAR(World(light).Rotation, rotation, 1e-6f);
}

TEST_F(TransformSystemTest, DirectionalLightProjectionFollowsItsSettings) {
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    auto& settings{Registry.get<DirectionalLight>(light)};
    settings.ShadowHalfExtent = 25.f;
    settings.ShadowNearPlane = 2.f;
    settings.ShadowFarPlane = 80.f;
    Update();
    EXPECT_MAT4_NEAR(Registry.get<Projection>(light).Matrix, glm::ortho(-25.f, 25.f, -25.f, 25.f, 2.f, 80.f), 1e-6f);
}

TEST_F(TransformSystemTest, DirectionalLightDoesNotMoveWithoutAnActiveCamera) {
    CameraFactory::CreateEditorCamera(Registry, {10.f, 0.f, 0.f}, 90.f, 1.f, 0.1f, 100.f, CameraType::Perspective);
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    Update();
    EXPECT_VEC3_NEAR(World(light).Position, glm::vec3{0.f}, 0.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// LightFactory
// ---------------------------------------------------------------------------------------------------------------------

TEST(LightFactory, AddsEverythingTheRendererNeeds) {
    entt::registry registry{};
    const auto light{registry.create()};
    LightFactory::AddDirectionalLight(registry, light);
    EXPECT_TRUE((registry.all_of<DirectionalLight, WorldTransform, ViewTransform, Projection>(light)));
}

TEST(LightFactory, DefaultDirectionPointsDownAndForward) {
    entt::registry registry{};
    const auto light{registry.create()};
    LightFactory::AddDirectionalLight(registry, light);
    const auto direction{registry.get<WorldTransform>(light).Value.Rotation * glm::vec3{0.f, 0.f, -1.f}};
    EXPECT_VEC3_NEAR(direction, glm::vec3(0.f, -std::sin(glm::radians(60.f)), -std::cos(glm::radians(60.f))), 1e-5f);
}

TEST(LightFactory, CanBeAppliedTwice) {
    entt::registry registry{};
    const auto light{registry.create()};
    LightFactory::AddDirectionalLight(registry, light);
    registry.get<DirectionalLight>(light).ShadowDistance = 5.f;
    LightFactory::AddDirectionalLight(registry, light);
    EXPECT_FLOAT_EQ(registry.get<DirectionalLight>(light).ShadowDistance, DirectionalLight{}.ShadowDistance);
}

TEST(LightFactory, DefaultShadowRangeCoversBothSidesOfTheCamera) {
    const DirectionalLight light{};
    EXPECT_GE(light.ShadowFarPlane, 2.f * light.ShadowDistance);
    EXPECT_GT(light.ShadowNearPlane, 0.f);
    EXPECT_LT(light.ShadowNearPlane, light.ShadowFarPlane);
}
