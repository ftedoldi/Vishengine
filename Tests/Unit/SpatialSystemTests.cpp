#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Components/OctreeLocation.h"
#include "Components/RenderingComponents.h"
#include "Components/WorldBoundingBox.h"
#include "Core/EntityUtils.h"
#include "Systems/CameraSystem.h"
#include "Systems/SpatialSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>

using SceneTesting::AddMeshEntity;
using SceneTesting::MakeBoxNode;
using testing::UnorderedElementsAre;

namespace {

// Runs the systems in the same order as the game loop. The camera looks down -Z from the origin.
class SpatialSystemTest : public testing::Test {
protected:
    void Start() {
        CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
        Transforms.Init(Registry);
        Spatial.Init();
    }

    void Frame() {
        Transforms.Update(Registry, Dispatcher);
        Cameras.Update(Registry);
        Spatial.Update(Registry);
    }

    void MoveTo(const entt::entity entity, const glm::vec3 position) {
        Registry.get<RelativeTransform>(entity).Value.Position = position;
        Registry.emplace_or_replace<TransformDirtyFlag>(entity);
    }

    bool IsRenderable(const entt::entity entity) { return Registry.all_of<RenderableTag>(entity); }

    // The default frustum contains everything.
    bool IsInOctree(const entt::entity entity) {
        const auto entities{Tree.QueryFrustum(Frustum{})};
        return std::ranges::find(entities, entity) != entities.end();
    }

    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
    Octree Tree{};
    TransformSystem Transforms{};
    CameraSystem Cameras{};
    SpatialSystem Spatial{&Tree, Registry, Dispatcher};
    entt::entity CameraEntity{};
};

}

TEST_F(SpatialSystemTest, OnlyVisibleEntitiesAreRenderable) {
    const auto visible{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto behind{MakeBoxNode(Registry, {0.f, 0.f, 10.f})};
    const auto beside{MakeBoxNode(Registry, {50.f, 0.f, -10.f})};
    const auto tooFar{MakeBoxNode(Registry, {0.f, 0.f, -200.f})};
    Start();
    Frame();
    EXPECT_TRUE(IsRenderable(visible));
    EXPECT_FALSE(IsRenderable(behind));
    EXPECT_FALSE(IsRenderable(beside));
    EXPECT_FALSE(IsRenderable(tooFar));
}

TEST_F(SpatialSystemTest, MeshesFollowTheVisibilityOfTheirNode) {
    const auto visible{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto meshA{AddMeshEntity(Registry, visible)};
    const auto meshB{AddMeshEntity(Registry, visible)};
    const auto hidden{MakeBoxNode(Registry, {0.f, 0.f, 10.f})};
    const auto hiddenMesh{AddMeshEntity(Registry, hidden)};
    Start();
    Frame();
    EXPECT_TRUE(IsRenderable(meshA));
    EXPECT_TRUE(IsRenderable(meshB));
    EXPECT_FALSE(IsRenderable(hiddenMesh));
}

TEST_F(SpatialSystemTest, VisibilityIsRefreshedWhenAnEntityMoves) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    MakeBoxNode(Registry, {30.f, 0.f, 30.f});
    Start();
    Frame();
    ASSERT_TRUE(IsRenderable(entity));

    MoveTo(entity, {0.f, 0.f, 10.f});
    Frame();
    EXPECT_FALSE(IsRenderable(entity));

    MoveTo(entity, {0.f, 0.f, -50.f});
    Frame();
    EXPECT_TRUE(IsRenderable(entity));
}

TEST_F(SpatialSystemTest, EntitiesChangeOctantWhenTheyMove) {
    // In opposite octants, away from the planes that divide them: neither is stored in the root.
    const auto hidden{MakeBoxNode(Registry, {20.f, 20.f, 40.f})};
    MakeBoxNode(Registry, {-20.f, -20.f, -40.f});
    Start();
    Frame();
    ASSERT_FALSE(IsRenderable(hidden));
    const auto* const nodeBefore{Registry.get<OctreeLocation>(hidden).Node};
    ASSERT_NE(nodeBefore, Tree.GetRootNode());

    MoveTo(hidden, {-2.f, -2.f, -30.f});
    Frame();

    EXPECT_NE(Registry.get<OctreeLocation>(hidden).Node, nodeBefore);
    EXPECT_TRUE(IsRenderable(hidden)) << "the octant it comes from is outside the view";
}

TEST_F(SpatialSystemTest, VisibilityIsRefreshedWhenTheCameraTurns) {
    const auto ahead{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto behind{MakeBoxNode(Registry, {0.f, 0.f, 10.f})};
    Start();
    Frame();

    Registry.get<RelativeTransform>(CameraEntity).Value.Rotation = glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f});
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    Frame();

    EXPECT_FALSE(IsRenderable(ahead));
    EXPECT_TRUE(IsRenderable(behind));
}

TEST_F(SpatialSystemTest, ChildrenMoveInTheOctreeWithTheirParent) {
    const auto parent{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto child{MakeBoxNode(Registry, {2.f, 0.f, 0.f}, 0.5f, parent)};
    Start();
    Frame();
    ASSERT_TRUE(IsRenderable(child));

    MoveTo(parent, {0.f, 0.f, 300.f});
    Frame();
    EXPECT_FALSE(IsRenderable(child));
    EXPECT_TRUE(IsInOctree(child));
}

TEST_F(SpatialSystemTest, EntitiesCreatedAfterInitAreInserted) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    Frame();

    const auto inside{MakeBoxNode(Registry, {0.f, 0.f, -10.f}, 0.1f)};
    const auto outsideTheRoot{MakeBoxNode(Registry, {0.f, 0.f, -80.f})};
    Frame();

    EXPECT_TRUE(Registry.all_of<OctreeLocation>(inside));
    EXPECT_TRUE(IsRenderable(inside));
    EXPECT_TRUE(IsRenderable(outsideTheRoot)) << "the octree must grow to include imported models";
}

TEST_F(SpatialSystemTest, EntitiesAddedToAnInitiallyEmptySceneAreVisible) {
    Start();
    Frame();
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -60.f})};
    Frame();
    EXPECT_TRUE(IsRenderable(entity));
}

TEST_F(SpatialSystemTest, DestroyedEntitiesLeaveTheOctree) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto other{MakeBoxNode(Registry, {0.f, 0.f, -20.f})};
    Start();
    Frame();

    Registry.destroy(entity);

    EXPECT_FALSE(IsInOctree(entity));
    EXPECT_TRUE(IsInOctree(other));
    EXPECT_NO_FATAL_FAILURE(Frame());
}

TEST_F(SpatialSystemTest, AnEntityMovedAndDestroyedInTheSameFrameIsIgnored) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    MakeBoxNode(Registry, {0.f, 0.f, -20.f});
    Start();
    Frame();

    MoveTo(entity, {0.f, 5.f, -10.f});
    Transforms.Update(Registry, Dispatcher);
    Registry.destroy(entity);
    Spatial.Update(Registry);

    EXPECT_FALSE(IsInOctree(entity));
}

TEST_F(SpatialSystemTest, DeletingAHierarchyRemovesAllOfItFromTheOctree) {
    const auto parent{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto child{MakeBoxNode(Registry, {1.f, 0.f, 0.f}, 0.5f, parent)};
    AddMeshEntity(Registry, child);
    const auto survivor{MakeBoxNode(Registry, {0.f, 0.f, -20.f})};
    Start();
    Frame();

    EntityUtils::DestroyHierarchy(Registry, Dispatcher, parent);
    Frame();

    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), UnorderedElementsAre(survivor));
}

TEST_F(SpatialSystemTest, EntitiesWithoutAWorldBoundingBoxAreNotRenderable) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Start();
    Frame();
    Registry.remove<WorldBoundingBox>(entity);
    Frame();
    EXPECT_FALSE(IsRenderable(entity));
}

TEST_F(SpatialSystemTest, EntitiesWithoutABoundingBoxAreLeftOut) {
    const auto entity{SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, -10.f}})};
    Start();
    Frame();
    EXPECT_FALSE(Registry.all_of<OctreeLocation>(entity));
    EXPECT_FALSE(IsRenderable(entity));
}

TEST_F(SpatialSystemTest, CullingUsesOnlyTheActiveCamera) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Start();
    Registry.remove<ActiveCameraTag>(CameraEntity);
    Frame();
    EXPECT_FALSE(IsRenderable(entity));
}

TEST_F(SpatialSystemTest, StopsListeningToTheRegistryWhenDestroyed) {
    entt::registry registry{};
    const auto entity{MakeBoxNode(registry, glm::vec3{0.f})};
    Octree tree{};
    {
        entt::dispatcher dispatcher{};
        const SpatialSystem system{&tree, registry, dispatcher};
        TransformSystem{}.Init(registry);
        system.Init();
    }
    EXPECT_NO_FATAL_FAILURE(registry.destroy(entity));
}
