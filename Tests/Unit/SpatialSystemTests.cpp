#include "Components/BoundingBox.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/Raycaster.h"
#include "DataStructures/Box.h"
#include "DataStructures/Frustum.h"
#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Components/OctreeLocation.h"
#include "Core/EntityUtils.h"
#include "Core/Reflection/RegistryBindings.h"
#include "DataStructures/Octree.h"
#include "Resources/SpatialCandidates.h"
#include "Systems/SpatialSystem.h"
#include "Systems/TransformSystem.h"
#include "Threading/ThreadPool.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <vector>

using SceneTesting::AddMeshEntity;
using SceneTesting::MakeBoxNode;
using testing::UnorderedElementsAre;

namespace {

// Where box i of a grid of rows of 40, 3 m apart, starts.
glm::vec3 GridPosition(const int i) {
    const auto column{i % 40};
    const auto row{i / 40};
    return {static_cast<float>(column) * 3.f, 0.f, static_cast<float>(row) * 3.f};
}

// Runs the systems in the same order as the game loop.
class SpatialSystemTest : public testing::Test {
protected:
    void Start() {
        Transforms.Init(Registry);
        RegistryBindings::ConnectOctree(Registry);
        SpatialSystem::Init(Registry);
    }

    void Frame() {
        Transforms.Update(Registry);
        Spatial.Update(Registry);
    }

    void MoveTo(const entt::entity entity, const glm::vec3 position) {
        Registry.get<RelativeTransform>(entity).Value.Position = position;
        Registry.emplace_or_replace<TransformDirtyFlag>(entity);
    }

    auto& Candidates() { return Registry.storage<entt::reactive>(SpatialCandidates); }

    // The default frustum contains everything.
    bool IsInOctree(const entt::entity entity) {
        const auto entities{Tree.QueryFrustum(Frustum{})};
        return std::ranges::find(entities, entity) != entities.end();
    }

    // Whether a ray falling on position finds the entity.
    bool IsFoundAt(const entt::entity entity, const glm::vec3 position) {
        const auto hit{Tree.Raycast(Ray{position + glm::vec3{0.f, 5.f, 0.f}, {0.f, -1.f, 0.f}, 10.f}, Registry)};
        return hit && hit->Entity == entity;
    }

    entt::registry Registry{};
    Octree& Tree{Registry.ctx().emplace<Octree>()};
    TransformSystem Transforms{};
    SpatialSystem Spatial{};
};

}

TEST_F(SpatialSystemTest, InitInsertsTheEntitiesWithABoundingBox) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto withoutBox{SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, -10.f}})};
    Start();
    EXPECT_TRUE(IsInOctree(entity));
    EXPECT_TRUE(IsFoundAt(entity, {0.f, 0.f, -10.f}));
    EXPECT_FALSE(Registry.all_of<OctreeLocation>(withoutBox));
}

TEST_F(SpatialSystemTest, EntitiesChangeOctantWhenTheyMove) {
    // In opposite octants, away from the planes that divide them: neither is stored in the root.
    const auto entity{MakeBoxNode(Registry, {20.f, 20.f, 40.f})};
    // Enough entities for the tree to be split.
    for (int i{0}; i < 40; ++i) {
        MakeBoxNode(Registry, {-20.f, -20.f, -40.f + static_cast<float>(i)});
    }
    Start();
    Frame();
    const auto* const nodeBefore{Registry.get<OctreeLocation>(entity).Node};
    ASSERT_NE(nodeBefore, Tree.GetRootNode());
    // Not the address: nodes are reused.
    const auto centerBefore{nodeBefore->Center};

    MoveTo(entity, {-2.f, -2.f, -30.f});
    Frame();

    EXPECT_NE(Registry.get<OctreeLocation>(entity).Node->Center, centerBefore);
    EXPECT_TRUE(IsFoundAt(entity, {-2.f, -2.f, -30.f}));
    EXPECT_FALSE(IsFoundAt(entity, {20.f, 20.f, 40.f}));
}

TEST_F(SpatialSystemTest, ManyMovedEntitiesAreFoundWithTheThreads) {
    // A few chunks of the parallel loop, and some entities without a box among them.
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 3000; ++i) {
        const auto column{i % 60};
        const auto row{i / 60};
        entities.push_back(MakeBoxNode(Registry, {static_cast<float>(column) * 2.f, 0.f, static_cast<float>(row) * -2.f}, 0.4f));
        SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, static_cast<float>(i)}});
    }
    ThreadPool threads{4};
    Spatial = SpatialSystem{&threads};
    Start();
    Frame();

    for (const auto entity : entities) {
        MoveTo(entity, Registry.get<RelativeTransform>(entity).Value.Position + glm::vec3{0.f, 50.f, 0.f});
    }
    Frame();
    for (std::size_t i{0}; i < entities.size(); i += 7) {
        const auto& position{Registry.get<RelativeTransform>(entities[i]).Value.Position};
        ASSERT_TRUE(IsFoundAt(entities[i], position)) << i;
        ASSERT_FALSE(IsFoundAt(entities[i], position - glm::vec3{0.f, 50.f, 0.f})) << i;
    }
}

TEST_F(SpatialSystemTest, ChildrenMoveInTheOctreeWithTheirParent) {
    const auto parent{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto child{MakeBoxNode(Registry, {2.f, 0.f, 0.f}, 0.5f, parent)};
    Start();
    Frame();
    ASSERT_TRUE(IsFoundAt(child, {2.f, 0.f, -10.f}));

    MoveTo(parent, {0.f, 0.f, 300.f});
    Frame();
    EXPECT_TRUE(IsFoundAt(child, {2.f, 0.f, 300.f}));
    EXPECT_FALSE(IsFoundAt(child, {2.f, 0.f, -10.f}));
}

TEST_F(SpatialSystemTest, EntitiesCreatedAfterInitAreInserted) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    Frame();

    const auto inside{MakeBoxNode(Registry, {0.3f, 0.f, -10.f}, 0.1f)};
    const auto outsideTheRoot{MakeBoxNode(Registry, {0.f, 0.f, -80.f})};
    Frame();

    EXPECT_TRUE(Registry.all_of<OctreeLocation>(inside));
    EXPECT_TRUE(IsInOctree(inside));
    EXPECT_TRUE(IsFoundAt(outsideTheRoot, {0.f, 0.f, -80.f})) << "the octree must grow to include imported models";
}

TEST_F(SpatialSystemTest, EntitiesAddedToAnInitiallyEmptySceneAreFound) {
    Start();
    Frame();
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -60.f})};
    Frame();
    EXPECT_TRUE(IsFoundAt(entity, {0.f, 0.f, -60.f}));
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
    Transforms.Update(Registry);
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

    EntityUtils::DestroyHierarchy(Registry, parent);
    Frame();

    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), UnorderedElementsAre(survivor));
}

TEST_F(SpatialSystemTest, AnEntityThatGetsABoundingBoxLaterIsInserted) {
    Start();
    const auto entity{SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, -10.f}})};
    Frame();
    EXPECT_FALSE(Registry.all_of<OctreeLocation>(entity));
    Registry.emplace<BoundingBox>(entity, Box{glm::vec3{-1.f}, glm::vec3{1.f}});
    Frame();
    EXPECT_TRUE(IsFoundAt(entity, {0.f, 0.f, -10.f}));
}

TEST_F(SpatialSystemTest, AnEntityCreatedAndDestroyedInTheSameFrameIsIgnored) {
    Start();
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Registry.destroy(entity);
    const auto recycled{MakeBoxNode(Registry, {5.f, 0.f, -10.f})};
    Frame();
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), UnorderedElementsAre(recycled));
}

TEST_F(SpatialSystemTest, ManyMovingEntitiesStayFindable) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 1000; ++i) {
        entities.push_back(MakeBoxNode(Registry, GridPosition(i)));
    }
    Start();
    for (int frame{1}; frame <= 20; ++frame) {
        for (int i{0}; i < 1000; ++i) {
            MoveTo(entities[static_cast<std::size_t>(i)], GridPosition(i) + glm::vec3{static_cast<float>(frame) * 2.5f, 0.f, 0.f});
        }
        Frame();
    }
    for (int i{0}; i < 1000; i += 37) {
        EXPECT_TRUE(IsFoundAt(entities[static_cast<std::size_t>(i)], GridPosition(i) + glm::vec3{50.f, 0.f, 0.f}));
    }
    EXPECT_EQ(Tree.QueryFrustum(Frustum{}).size(), 1000u);
}

TEST_F(SpatialSystemTest, AnEntityThatMovesTwiceInAFrameIsInsertedOnce) {
    Start();
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Transforms.Update(Registry);
    MoveTo(entity, {5.f, 0.f, -10.f});
    Transforms.Update(Registry);
    Spatial.Update(Registry);
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), UnorderedElementsAre(entity));
    EXPECT_TRUE(IsFoundAt(entity, {5.f, 0.f, -10.f}));
}

TEST_F(SpatialSystemTest, TheOrderOfTheComponentsDoesNotMatter) {
    Start();
    const auto entity{Registry.create()};
    Registry.emplace<BoundingBox>(entity, Box{glm::vec3{-1.f}, glm::vec3{1.f}});
    Frame();
    EXPECT_FALSE(Registry.all_of<OctreeLocation>(entity));
    Registry.emplace<WorldTransform>(entity).Value.Position = {0.f, 0.f, -10.f};
    Frame();
    EXPECT_TRUE(IsFoundAt(entity, {0.f, 0.f, -10.f}));
}

TEST_F(SpatialSystemTest, TheCandidatesLastOneUpdate) {
    Start();
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    SceneTesting::MakeNode(Registry);
    EXPECT_EQ(Candidates().size(), 2u);
    Frame();
    EXPECT_TRUE(Candidates().empty());
}

TEST_F(SpatialSystemTest, DestroyedEntitiesAreNoLongerCandidates) {
    Start();
    // The identifiers are reused over and over.
    for (int i{0}; i < 5; ++i) {
        const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
        Registry.destroy(entity);
        EXPECT_TRUE(Candidates().empty());
    }
    const auto survivor{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Frame();
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), UnorderedElementsAre(survivor));
}

TEST_F(SpatialSystemTest, TheBindingsCanBeConnectedTwice) {
    Start();
    RegistryBindings::ConnectOctree(Registry);
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    EXPECT_EQ(Candidates().size(), 1u);
    Frame();
    Registry.destroy(entity);
    EXPECT_TRUE(Tree.QueryFrustum(Frustum{}).empty());
}

TEST_F(SpatialSystemTest, DoesNothingBeforeInit) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    EXPECT_NO_FATAL_FAILURE(Frame());
    EXPECT_FALSE(Registry.all_of<OctreeLocation>(entity));
}

TEST_F(SpatialSystemTest, WorksWithoutItsResources) {
    entt::registry registry{};
    EXPECT_NO_FATAL_FAILURE(SpatialSystem{}.Update(registry));
}
