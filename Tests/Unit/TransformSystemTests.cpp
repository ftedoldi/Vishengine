#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/WorldBoundingBox.h"
#include "Core/LightFactory.h"
#include "Core/ThreadPool.h"
#include "Coordinates/CoordinateUtils.h"
#include "Resources/TransformChanges.h"
#include "Systems/DestroyEventsSystem.h"
#include "Systems/DirectionalLightSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <random>
#include <set>
#include <string>
#include <thread>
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
    // One frame: the changes are discarded at the end of it.
    void Update() {
        DestroyEventsSystem::Update(Registry);
        System.Update(Registry);
    }

    // The changes of the last update.
    std::vector<entt::entity> Updated() { return Registry.ctx().emplace<TransformChanges>().Entities; }

    void MoveTo(const entt::entity entity, const glm::vec3 position) {
        Registry.get<RelativeTransform>(entity).Value.Position = position;
        Registry.emplace_or_replace<TransformDirtyFlag>(entity);
    }

    const Transform& World(const entt::entity entity) { return Registry.get<WorldTransform>(entity).Value; }

    entt::registry Registry{};
    TransformSystem System{};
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

TEST_F(TransformSystemTest, InitReportsNoChanges) {
    MakeNode(Registry);
    System.Init(Registry);
    EXPECT_THAT(Updated(), IsEmpty());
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

TEST_F(TransformSystemTest, TheChangesLastOneFrame) {
    for (int i{0}; i < 100; ++i) {
        MakeNode(Registry);
    }
    Update();
    EXPECT_EQ(Updated().size(), 100u);
    Update();
    EXPECT_THAT(Updated(), IsEmpty()) << "nothing changed";
}

TEST_F(TransformSystemTest, ChildrenAndMeshesThatNoLongerExistAreSkipped) {
    const auto root{MakeNode(Registry)};
    const auto destroyedChild{MakeNode(Registry, Transform{}, root)};
    const auto child{MakeNode(Registry, Transform{}, root)};
    const auto destroyedMesh{AddMeshEntity(Registry, root)};
    const auto mesh{AddMeshEntity(Registry, root)};
    Update();
    Registry.destroy(destroyedChild);
    Registry.destroy(destroyedMesh);
    MoveTo(root, {1.f, 0.f, 0.f});
    Update();
    EXPECT_THAT(Updated(), UnorderedElementsAre(root, child));
    EXPECT_VEC3_NEAR(World(mesh).Position, glm::vec3(1.f, 0.f, 0.f), 1e-5f);
}

TEST_F(TransformSystemTest, AnEmptySceneCanBeUpdated) {
    EXPECT_NO_FATAL_FAILURE(System.Init(Registry));
    EXPECT_NO_FATAL_FAILURE(Update());
    EXPECT_THAT(Updated(), IsEmpty());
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
    EXPECT_THAT(Updated(), IsEmpty());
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
    EXPECT_THAT(Updated(), UnorderedElementsAre(root, child, grandchild));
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
    EXPECT_THAT(Updated(), UnorderedElementsAre(child));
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
    EXPECT_THAT(Updated(), UnorderedElementsAre(root, child, grandchild)) << "every entity exactly once";
}

TEST_F(TransformSystemTest, ChildrenCreatedBeforeTheirParentAreHandled) {
    const auto child{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}})};
    const auto parent{MakeNode(Registry, Transform{{0.f, 2.f, 0.f}})};
    Registry.get<Relationship>(child).Parent = parent;
    Registry.get<Relationship>(parent).Children.push_back(child);
    Update();
    EXPECT_VEC3_NEAR(World(child).Position, glm::vec3(1.f, 2.f, 0.f), 1e-5f);
    EXPECT_THAT(Updated(), UnorderedElementsAre(child, parent));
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
    EXPECT_EQ(Updated().size(), 200u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Directional lights
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The transform system and the directional light system, as in a frame.
class DirectionalLightSystemTest : public TransformSystemTest {
protected:
    void Update() {
        TransformSystemTest::Update();
        DirectionalLightSystem::Update(Registry);
    }
};

}

TEST_F(DirectionalLightSystemTest, WorksWithoutLightsAndCameras) {
    EXPECT_NO_FATAL_FAILURE(DirectionalLightSystem::Update(Registry));
}

TEST_F(DirectionalLightSystemTest, TheShadowViewpointStaysBehindTheActiveCamera) {
    SceneTesting::MakeActiveEditorCamera(Registry, {10.f, 20.f, 30.f});
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    Registry.get<DirectionalLight>(light).ShadowDistance = 50.f;

    Update();

    const auto viewpoint{Registry.get<ViewTransform>(light).Value.Invert()};
    const auto direction{World(light).Rotation * glm::vec3{0.f, 0.f, -1.f}};
    EXPECT_VEC3_NEAR(viewpoint.Position, glm::vec3(10.f, 20.f, 30.f) - direction * 50.f, 1e-3f);
    EXPECT_ROTATION_NEAR(viewpoint.Rotation, World(light).Rotation, 1e-5f);
    // The camera sits on the axis of the light, ShadowDistance in front of it.
    EXPECT_VEC3_NEAR(Registry.get<ViewTransform>(light).Value.TransformPosition({10.f, 20.f, 30.f}), glm::vec3(0.f, 0.f, -50.f), 1e-3f);
}

TEST_F(DirectionalLightSystemTest, TheShadowViewpointFollowsTheCameraEvenIfTheLightIsNotDirty) {
    const auto camera{SceneTesting::MakeActiveEditorCamera(Registry)};
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    Update();
    const auto before{Registry.get<ViewTransform>(light).Value.Invert().Position};

    MoveTo(camera, {100.f, 0.f, 0.f});
    Update();

    EXPECT_VEC3_NEAR(Registry.get<ViewTransform>(light).Value.Invert().Position - before, glm::vec3(100.f, 0.f, 0.f), 1e-3f);
}

TEST_F(DirectionalLightSystemTest, TheTransformOfTheLightIsOnlyTheOneOfTheUser) {
    SceneTesting::MakeActiveEditorCamera(Registry, {10.f, 20.f, 30.f});
    const auto light{MakeNode(Registry, Transform{{1.f, 2.f, 3.f}, glm::angleAxis(0.5f, AxisY)})};
    LightFactory::AddDirectionalLight(Registry, light);
    Update();
    Update();
    EXPECT_TRANSFORM_NEAR(World(light), Registry.get<RelativeTransform>(light).Value, 1e-6f);
    EXPECT_ROTATION_NEAR(World(light).Rotation, glm::angleAxis(0.5f, AxisY), 1e-6f);
}

TEST_F(DirectionalLightSystemTest, TheScaleOfTheLightDoesNotAffectItsShadows) {
    SceneTesting::MakeActiveEditorCamera(Registry);
    const auto light{MakeNode(Registry, Transform{glm::vec3{0.f}, glm::angleAxis(0.5f, AxisY), 7.f})};
    LightFactory::AddDirectionalLight(Registry, light);
    Update();
    EXPECT_FLOAT_EQ(Registry.get<ViewTransform>(light).Value.Scale, 1.f);
}

TEST_F(DirectionalLightSystemTest, ADirtyLightKeepsItsShadowViewpoint) {
    SceneTesting::MakeActiveEditorCamera(Registry, {10.f, 20.f, 30.f});
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    Update();
    const auto view{Registry.get<ViewTransform>(light).Value};
    Registry.emplace_or_replace<TransformDirtyFlag>(light);
    TransformSystemTest::Update();
    EXPECT_TRANSFORM_NEAR(Registry.get<ViewTransform>(light).Value, view, 0.f);
}

TEST_F(DirectionalLightSystemTest, DirectionalLightProjectionFollowsItsSettings) {
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    auto& settings{Registry.get<DirectionalLight>(light)};
    settings.ShadowHalfExtent = 25.f;
    settings.ShadowNearPlane = 2.f;
    settings.ShadowFarPlane = 80.f;
    Update();
    EXPECT_MAT4_NEAR(Registry.get<Projection>(light).Matrix, glm::ortho(-25.f, 25.f, -25.f, 25.f, 2.f, 80.f), 1e-6f);
}

TEST_F(DirectionalLightSystemTest, TheShadowViewpointDoesNotMoveWithoutAnActiveCamera) {
    EditorCameraFactory::CreateEditorCamera(Registry, {10.f, 0.f, 0.f}, 90.f, 1.f, 0.1f, 100.f, CameraType::Perspective);
    const auto light{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, light);
    Update();
    EXPECT_VEC3_NEAR(Registry.get<ViewTransform>(light).Value.Position, glm::vec3{0.f}, 0.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// LightFactory
// ---------------------------------------------------------------------------------------------------------------------

TEST(LightFactory, AddsEverythingTheRendererNeeds) {
    entt::registry registry{};
    const auto light{registry.create()};
    LightFactory::AddDirectionalLight(registry, light);
    EXPECT_TRUE((registry.all_of<DirectionalLight, RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship, ViewTransform, Projection>(light)));
}

TEST(LightFactory, APointLightIsACompleteEntity) {
    entt::registry registry{};
    const auto light{registry.create()};
    LightFactory::AddPointLight(registry, light);
    EXPECT_TRUE((registry.all_of<PointLight, BoundingBox, RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship>(light)));
    EXPECT_GT(registry.get<PointLight>(light).Diffuse.r, 0.f);
}

TEST(LightFactory, APointLightKeepsTheTransformOfItsEntity) {
    entt::registry registry{};
    const auto entity{MakeNode(registry, Transform{{1.f, 2.f, 3.f}})};
    LightFactory::AddPointLight(registry, entity);
    EXPECT_VEC3_NEAR(registry.get<RelativeTransform>(entity).Value.Position, glm::vec3(1.f, 2.f, 3.f), 0.f);
}

TEST(LightFactory, DefaultDirectionPointsDownAndForward) {
    entt::registry registry{};
    const auto light{registry.create()};
    LightFactory::AddDirectionalLight(registry, light);
    const auto direction{registry.get<RelativeTransform>(light).Value.Rotation * glm::vec3{0.f, 0.f, -1.f}};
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

// ---------------------------------------------------------------------------------------------------------------------
// Parallel updates
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A scene with many nodes, the same for the same seed. maxDepth 1: only roots.
struct LargeScene {
    LargeScene(const unsigned seed, const int nodeCount, const int maxDepth) : Random{seed} {
        std::vector<int> depths{};
        for (int i{0}; i < nodeCount; ++i) {
            auto parent{entt::entity{entt::null}};
            int depth{1};
            // A tenth of the nodes are roots; the others prefer the last nodes, to make deep hierarchies as well as wide ones.
            if (i > 0 && maxDepth > 1 && Random() % 10 != 0) {
                const auto candidate{Random() % 2 == 0 ? static_cast<std::size_t>(i - 1) : Random() % static_cast<std::size_t>(i)};
                if (depths[candidate] < maxDepth) {
                    parent = Nodes[candidate];
                    depth = depths[candidate] + 1;
                }
            }
            depths.push_back(depth);
            Nodes.push_back(MakeNode(Registry, NextTransform(), parent));
            if (Random() % 2 == 0) {
                Registry.emplace<BoundingBox>(Nodes.back(), Box{glm::vec3{-1.f}, glm::vec3{1.f, 2.f, 3.f}});
            }
            for (auto meshCount{Random() % 3}; meshCount > 0; --meshCount) {
                SceneTesting::AddMeshEntity(Registry, Nodes.back());
            }
        }
        Registry.on_update<WorldTransform>().connect<&LargeScene::OnMeshChanged>(this);
    }

    Transform NextTransform() {
        std::uniform_real_distribution<float> value{-1.f, 1.f};
        const auto angle{value(Random) * 3.f};
        const glm::vec3 position{value(Random), value(Random), value(Random)};
        return Transform{position, glm::angleAxis(angle, glm::normalize(glm::vec3{position.y, 1.f, position.x})), 1.f + 0.1f * value(Random)};
    }

    void MoveSome(const int oneIn) {
        for (const auto node : Nodes) {
            if (Random() % static_cast<unsigned>(oneIn) == 0) {
                Registry.get<RelativeTransform>(node).Value = NextTransform();
                Registry.emplace_or_replace<TransformDirtyFlag>(node);
            }
        }
    }

    // One frame.
    void Update(TransformSystem& system) {
        DestroyEventsSystem::Update(Registry);
        system.Update(Registry);
        Updated = Registry.ctx().get<TransformChanges>().Entities;
    }

    void OnMeshChanged(entt::registry&, const entt::entity entity) {
        EXPECT_EQ(std::this_thread::get_id(), MainThread);
        ChangedMeshes.push_back(entity);
    }

    std::mt19937 Random;
    entt::registry Registry{};
    std::vector<entt::entity> Nodes{};
    std::vector<entt::entity> Updated{};
    std::vector<entt::entity> ChangedMeshes{};
    std::thread::id MainThread{std::this_thread::get_id()};
};

struct LargeSceneShape {
    const char* Name{};
    int NodeCount{};
    int MaxDepth{};
};

class ParallelTransforms : public testing::TestWithParam<LargeSceneShape> {};

}

TEST_P(ParallelTransforms, AreTheSameAsTheOnesComputedByOneThread) {
    const auto [name, nodeCount, maxDepth]{GetParam()};
    LargeScene serial{3, nodeCount, maxDepth};
    LargeScene parallel{3, nodeCount, maxDepth};
    ThreadPool pool{8};
    TransformSystem serialSystem{};
    TransformSystem parallelSystem{&pool};

    for (int frame{0}; frame < 12; ++frame) {
        if (frame == 0) {
            serialSystem.Init(serial.Registry);
            parallelSystem.Init(parallel.Registry);
        } else {
            serial.MoveSome(frame % 4 == 0 ? 1 : 4);
            parallel.MoveSome(frame % 4 == 0 ? 1 : 4);
            serial.Update(serialSystem);
            parallel.Update(parallelSystem);
        }

        // Not only the same results: also the same order, so that a run can be reproduced.
        ASSERT_EQ(serial.Updated, parallel.Updated);
        ASSERT_EQ(serial.ChangedMeshes, parallel.ChangedMeshes);
        ASSERT_EQ((std::set<entt::entity>{parallel.Updated.begin(), parallel.Updated.end()}.size()), parallel.Updated.size()) << "updated twice";
        ASSERT_TRUE(parallel.Registry.view<TransformDirtyFlag>().empty() || frame == 0);

        for (const auto node : serial.Nodes) {
            // Checked against the definition, not only against the other system.
            Transform expected{serial.Registry.get<RelativeTransform>(node).Value};
            for (auto parent{serial.Registry.get<Relationship>(node).Parent}; parent != entt::null; parent = serial.Registry.get<Relationship>(parent).Parent) {
                expected = serial.Registry.get<RelativeTransform>(parent).Value.Cumulate(expected);
            }
            const auto& actual{parallel.Registry.get<WorldTransform>(node).Value};
            ASSERT_LT(glm::length(actual.Position - expected.Position), 1e-2f) << "frame " << frame;
            ASSERT_EQ(actual.Position, serial.Registry.get<WorldTransform>(node).Value.Position);
            if (const auto* const meshNode{parallel.Registry.try_get<MeshNode>(node)}) {
                for (const auto mesh : meshNode->Meshes) {
                    ASSERT_EQ(parallel.Registry.get<WorldTransform>(mesh).Value.Position, actual.Position);
                }
            }
            ASSERT_EQ(parallel.Registry.all_of<WorldBoundingBox>(node), parallel.Registry.all_of<BoundingBox>(node));
            if (const auto* const worldBox{parallel.Registry.try_get<WorldBoundingBox>(node)}) {
                const auto box{CoordUtils::TransformBox(parallel.Registry.get<BoundingBox>(node).Box, actual)};
                ASSERT_EQ(worldBox->Box.Min, box.Min);
                ASSERT_EQ(worldBox->Box.Max, box.Max);
            }
        }
        serial.ChangedMeshes.clear();
        parallel.ChangedMeshes.clear();
    }
}

INSTANTIATE_TEST_SUITE_P(Scenes, ParallelTransforms,
                         testing::Values(LargeSceneShape{"Few", 50, 5}, LargeSceneShape{"OneChunk", 256, 1}, LargeSceneShape{"OneMoreThanAChunk", 257, 1},
                                         LargeSceneShape{"Flat", 5000, 1}, LargeSceneShape{"Shallow", 5000, 3}, LargeSceneShape{"Deep", 5000, 60}),
                         [](const auto& info) { return std::string{info.param.Name}; });

TEST(ParallelTransformsOfOneTree, AllTheChildrenOfARootAreMoved) {
    // The root is a single task: its children must be split anyway.
    entt::registry registry{};
    ThreadPool pool{8};
    TransformSystem system{&pool};
    const auto root{MakeNode(registry)};
    std::vector<entt::entity> children{};
    for (int i{0}; i < 5000; ++i) {
        children.push_back(MakeNode(registry, Transform{{static_cast<float>(i), 0.f, 0.f}}, root));
    }
    system.Init(registry);
    registry.clear<TransformDirtyFlag>();
    registry.get<RelativeTransform>(root).Value.Position = {0.f, 7.f, 0.f};
    registry.emplace_or_replace<TransformDirtyFlag>(root);
    system.Update(registry);
    for (int i{0}; i < 5000; ++i) {
        ASSERT_EQ(registry.get<WorldTransform>(children[static_cast<std::size_t>(i)]).Value.Position, glm::vec3(static_cast<float>(i), 7.f, 0.f));
    }
}
