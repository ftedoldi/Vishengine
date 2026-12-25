#include "Core/Raycaster.h"
#include "DataStructures/Box.h"
#include "DataStructures/Frustum.h"
#include "DataStructures/Plane.h"
#include "Support/GlmTesting.h"

#include "Components/BoundingBox.h"
#include "Components/OctreeLocation.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "DataStructures/Octree.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <random>
#include <vector>

using testing::IsEmpty;
using testing::UnorderedElementsAre;
using testing::UnorderedElementsAreArray;

namespace {

class OctreeTest : public testing::Test {
protected:
    entt::entity MakeBox(const glm::vec3 center, const float halfWidth = 0.5f) {
        const auto entity{Registry.create()};
        Registry.emplace<BoundingBox>(entity, Box{glm::vec3{-halfWidth}, glm::vec3{halfWidth}});
        Registry.emplace<WorldTransform>(entity).Value.Position = center;
        return entity;
    }

    void Move(const entt::entity entity, const glm::vec3 position) {
        Registry.get<WorldTransform>(entity).Value.Position = position;
        Tree.Update(entity, Registry);
    }

    const OC::Node& NodeOf(const entt::entity entity) { return *Registry.get<OctreeLocation>(entity).Node; }

    static int Depth(const OC::Node& node) {
        int depth{0};
        for (const auto* ancestor{node.Parent}; ancestor; ancestor = ancestor->Parent) {
            ++depth;
        }
        return depth;
    }

    static Box CellOf(const OC::Node& node) { return Box::FromCenterHalfExtents(node.Center, glm::vec3{node.HalfWidth}); }

    void CountNodes(const OC::Node& node, std::size_t& nodeCount) const {
        ++nodeCount;
        for (const auto* const child : node.Children) {
            if (child) {
                CountNodes(*child, nodeCount);
            }
        }
    }

    [[nodiscard]] std::size_t NodeCount() const {
        std::size_t nodeCount{0};
        CountNodes(*Tree.GetRootNode(), nodeCount);
        return nodeCount;
    }

    // Checks everything that must always hold, whatever happened to the tree.
    void ExpectConsistent(const std::vector<entt::entity>& entities) {
        const auto* const root{Tree.GetRootNode()};
        ASSERT_NE(root, nullptr);
        EXPECT_EQ(root->Parent, nullptr);

        std::map<entt::entity, std::vector<const OC::Node*>> nodesOfEntity{};
        const std::function<uint32_t(const OC::Node&)> visit{[&](const OC::Node& node) {
            auto entryCount{static_cast<uint32_t>(node.Entries.size())};
            for (uint32_t i{0}; i < node.Entries.size(); ++i) {
                const auto& entry{node.Entries[i]};
                nodesOfEntity[entry.Entity].push_back(&node);
                EXPECT_EQ(Registry.get<OctreeLocation>(entry.Entity).Node, &node) << "OctreeLocation must point to the node storing the entity";
                EXPECT_EQ(Registry.get<OctreeLocation>(entry.Entity).Index, i);
            }
            uint32_t childCount{0};
            for (int octant{0}; octant < 8; ++octant) {
                if (const auto* const child{node.Children[static_cast<std::size_t>(octant)]}) {
                    ++childCount;
                    EXPECT_EQ(child->Parent, &node);
                    EXPECT_NEAR(child->HalfWidth, node.HalfWidth * 0.5f, 1e-3f);
                    const auto offset{child->Center - node.Center};
                    EXPECT_EQ(octant, (offset.x > 0.f ? 1 : 0) | (offset.y > 0.f ? 2 : 0) | (offset.z > 0.f ? 4 : 0));
                    EXPECT_GT(child->SubtreeEntryCount, 0u) << "empty nodes must be deleted";
                    entryCount += visit(*child);
                }
            }
            EXPECT_EQ(node.ChildCount, childCount);
            EXPECT_EQ(node.SubtreeEntryCount, entryCount);
            return entryCount;
        }};
        visit(*root);
        EXPECT_EQ(Tree.GetNodeCount(), NodeCount()) << "nodes out of the tree must be reused";

        EXPECT_EQ(nodesOfEntity.size(), entities.size());
        for (const auto entity : entities) {
            ASSERT_EQ(nodesOfEntity[entity].size(), 1u) << "an entity must be stored in exactly one node";
            const auto& node{NodeOf(entity)};
            const auto entityBox{CoordUtils::ComputeWorldSpaceBox(entity, Registry)};
            constexpr glm::vec3 tolerance{1e-3f};
            const auto cell{CellOf(node)};
            EXPECT_TRUE(Box(cell.Min - tolerance, cell.Max + tolerance).Contains(Box{entityBox.GetCenter(), entityBox.GetCenter()})) << "not in its cell";
            const auto extent{entityBox.GetHalfExtents()};
            EXPECT_LE(std::max({extent.x, extent.y, extent.z}), node.HalfWidth + 1e-3f) << "too large for its cell";
        }
    }

    static Frustum MakeBoxFrustum(const Box& box) {
        Frustum frustum{};
        frustum.Planes = {Plane{{1.f, 0.f, 0.f}, -box.Min.x}, Plane{{-1.f, 0.f, 0.f}, box.Max.x},
                          Plane{{0.f, 1.f, 0.f}, -box.Min.y}, Plane{{0.f, -1.f, 0.f}, box.Max.y},
                          Plane{{0.f, 0.f, 1.f}, -box.Min.z}, Plane{{0.f, 0.f, -1.f}, box.Max.z}};
        return frustum;
    }

    entt::registry Registry{};
    Octree Tree{};
};

}

TEST_F(OctreeTest, HasNoRootBeforeInit) {
    EXPECT_EQ(Tree.GetRootNode(), nullptr);
    EXPECT_FALSE(Tree.Raycast(Ray{}, Registry).has_value());
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), IsEmpty());
}

TEST_F(OctreeTest, AnEmptySceneStartsFromADefaultVolume) {
    Tree.Init(Registry, 6);
    ASSERT_NE(Tree.GetRootNode(), nullptr);
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->Center, glm::vec3{0.f}, 0.f);
    EXPECT_FLOAT_EQ(Tree.GetRootNode()->HalfWidth, 10.f);
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), IsEmpty());
    EXPECT_FALSE(Tree.Raycast(Ray{}, Registry).has_value());
}

TEST_F(OctreeTest, RootIsTheCubeThatFitsTheScene) {
    MakeBox({-10.f, 0.f, 0.f}, 1.f);
    MakeBox({20.f, 6.f, -4.f}, 1.f);
    Tree.Init(Registry, 6);
    // The scene is [-11, 21] x [-1, 7] x [-5, 1].
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->Center, glm::vec3(5.f, 3.f, -2.f), 1e-4f);
    EXPECT_NEAR(Tree.GetRootNode()->HalfWidth, 16.f, 1e-4f);
}

TEST_F(OctreeTest, RootTakesTheWorldTransformIntoAccount) {
    const auto entity{MakeBox({5.f, 0.f, 0.f}, 1.f)};
    Registry.get<WorldTransform>(entity).Value.Scale = glm::vec3{3.f};
    Tree.Init(Registry, 6);
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->Center, glm::vec3(5.f, 0.f, 0.f), 1e-4f);
    EXPECT_NEAR(Tree.GetRootNode()->HalfWidth, 3.f, 1e-4f);
}

TEST_F(OctreeTest, CanBeInitializedAgain) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 100; ++i) {
        entities.push_back(MakeBox({static_cast<float>(i), 0.f, 0.f}));
    }
    Tree.Init(Registry, 6);
    Tree.Init(Registry, 6);
    ExpectConsistent(entities);
}

TEST_F(OctreeTest, InitInsertsEveryEntityWithABoundingBox) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 20; ++i) {
        entities.push_back(MakeBox({static_cast<float>(i) * 3.f, static_cast<float>(i % 5), static_cast<float>(i % 3) * 7.f}));
    }
    const auto withoutBox{Registry.create()};
    Registry.emplace<WorldTransform>(withoutBox);

    Tree.Init(Registry, 6);

    ExpectConsistent(entities);
    EXPECT_FALSE(Registry.all_of<OctreeLocation>(withoutBox));
}

TEST_F(OctreeTest, AFewEntitiesDoNotNeedChildren) {
    MakeBox({-50.f, -50.f, -50.f});
    MakeBox({50.f, 50.f, 50.f});
    Tree.Init(Registry, 10);
    EXPECT_EQ(NodeCount(), 1u);
}

TEST_F(OctreeTest, ManyEntitiesAreSplitAmongTheOctants) {
    std::vector<entt::entity> entities{};
    for (int octant{0}; octant < 8; ++octant) {
        for (int i{0}; i < 10; ++i) {
            entities.push_back(MakeBox({(octant & 1) ? 8.f : -8.f, (octant & 2) ? 8.f : -8.f, (octant & 4) ? 8.f : -8.f}));
        }
    }
    Tree.Init(Registry, 1);
    ExpectConsistent(entities);
    EXPECT_EQ(NodeCount(), 9u);
    for (std::size_t i{0}; i < entities.size(); ++i) {
        EXPECT_EQ(&NodeOf(entities[i]), Tree.GetRootNode()->Children[i / 10]);
    }
}

TEST_F(OctreeTest, ASmallEntityAcrossTheCenterIsStoredDeep) {
    // In a regular octree it would stay in the root, and be a candidate of every query.
    const auto center{MakeBox({0.f, 0.f, 0.f}, 0.1f)};
    std::mt19937 random{4};
    std::uniform_real_distribution<float> position{-50.f, 50.f};
    for (int i{0}; i < 2000; ++i) {
        MakeBox({position(random), position(random), position(random)}, 0.1f);
    }
    Tree.Init(Registry, 10);
    EXPECT_GE(Depth(NodeOf(center)), 2);
}

TEST_F(OctreeTest, LargeEntitiesStayInLargeNodes) {
    const auto large{MakeBox({30.f, 30.f, 30.f}, 20.f)};
    for (int i{0}; i < 100; ++i) {
        MakeBox({30.f + static_cast<float>(i % 10) * 0.1f, 30.f, 30.f}, 0.1f);
        MakeBox({-50.f, -50.f, -50.f}, 0.1f);
    }
    Tree.Init(Registry, 10);
    EXPECT_GE(NodeOf(large).HalfWidth, 20.f);
}

TEST_F(OctreeTest, ZeroMaxDepthKeepsEverythingInTheRoot) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 200; ++i) {
        entities.push_back(MakeBox({static_cast<float>(i), 0.f, 0.f}, 0.1f));
    }
    Tree.Init(Registry, 0);
    EXPECT_EQ(NodeCount(), 1u);
    ExpectConsistent(entities);
}

TEST_F(OctreeTest, InsertionStopsAtTheMaximumDepth) {
    // Too many entities in the same place.
    std::vector<entt::entity> entities{MakeBox({100.f, 100.f, 100.f}, 0.f)};
    for (int i{0}; i < 100; ++i) {
        entities.push_back(MakeBox({-100.f, -100.f, -100.f}, 0.f));
    }
    Tree.Init(Registry, 3);
    EXPECT_EQ(Depth(NodeOf(entities.back())), 3);
    ExpectConsistent(entities);
}

TEST_F(OctreeTest, RemovedEntitiesAreNotFoundAnyMore) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 200; ++i) {
        entities.push_back(MakeBox({static_cast<float>(i) * 2.f, 0.f, 0.f}));
    }
    Tree.Init(Registry, 8);
    std::mt19937 random{2};
    std::ranges::shuffle(entities, random);
    while (!entities.empty()) {
        const auto entity{entities.back()};
        Tree.Remove(entity, Registry);
        Registry.remove<OctreeLocation>(entity);
        entities.pop_back();
        ASSERT_NO_FATAL_FAILURE(ExpectConsistent(entities));
        ASSERT_FALSE(HasFailure()) << entities.size() << " entities left";
    }
    EXPECT_EQ(NodeCount(), 1u) << "no empty node is left behind";
}

TEST_F(OctreeTest, EntitiesCanBeInsertedLater) {
    std::vector<entt::entity> entities{MakeBox({0.f, 0.f, 0.f})};
    Tree.Init(Registry, 8);
    for (int i{0}; i < 300; ++i) {
        entities.push_back(MakeBox({static_cast<float>(i % 17) * 5.f, static_cast<float>(i % 5), static_cast<float>(i % 23) * 5.f}));
        Tree.Insert(entities.back(), Registry);
    }
    ExpectConsistent(entities);
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), UnorderedElementsAreArray(entities));
}

TEST_F(OctreeTest, NodesAreMergedWhenTheEntitiesLeave) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 500; ++i) {
        const auto x{i % 8};
        const auto y{i / 8 % 8};
        const auto z{i / 64};
        entities.push_back(MakeBox({static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)}, 0.1f));
    }
    Tree.Init(Registry, 10);
    EXPECT_GT(NodeCount(), 20u);
    for (std::size_t i{4}; i < entities.size(); ++i) {
        Tree.Remove(entities[i], Registry);
        Registry.remove<OctreeLocation>(entities[i]);
    }
    EXPECT_EQ(NodeCount(), 1u);
    entities.resize(4);
    ExpectConsistent(entities);
}

TEST_F(OctreeTest, AFewFarEntitiesKeepAConsistentRoot) {
    const auto a{MakeBox({1.f, 1.f, 1.f})};
    const auto b{MakeBox({-1.f, -1.f, -1.f})};
    const auto c{MakeBox({0.f, 0.f, 0.f})};
    Tree.Init(Registry, 8);
    // The root is a leaf: it must not shrink to an octant while the entities are in different ones.
    for (const auto position : {glm::vec3{300.f, 0.f, 0.f}, glm::vec3{-300.f, 200.f, 0.f}, glm::vec3{5.f, -90.f, 700.f}, glm::vec3{1.f}}) {
        Move(a, position);
        ExpectConsistent({a, b, c});
        Move(b, position * -0.7f);
        ExpectConsistent({a, b, c});
        // Removing an entity merges the children of the root, which becomes a leaf.
        const auto temporary{MakeBox(position * 0.5f)};
        Tree.Insert(temporary, Registry);
        Tree.Remove(temporary, Registry);
        Registry.destroy(temporary);
        EXPECT_EQ(NodeCount(), 1u);
        ExpectConsistent({a, b, c});
    }
}

TEST_F(OctreeTest, RaycastReturnsTheClosestEntity) {
    const auto closest{MakeBox({0.f, 0.f, -5.f})};
    MakeBox({0.f, 0.f, -15.f});
    MakeBox({8.f, 0.f, -2.f});
    Tree.Init(Registry, 6);

    const auto hit{Tree.Raycast(Ray{{0.f, 0.f, 0.f}, {0.f, 0.f, -1.f}}, Registry)};
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->Entity, closest);
    EXPECT_NEAR(hit->Distance, 4.5f, 1e-4f);
    EXPECT_VEC3_NEAR(hit->Point, glm::vec3(0.f, 0.f, -4.5f), 1e-4f);
}

TEST_F(OctreeTest, RaycastMisses) {
    MakeBox({0.f, 0.f, -5.f});
    MakeBox({10.f, 0.f, -5.f});
    Tree.Init(Registry, 6);
    EXPECT_FALSE(Tree.Raycast(Ray{{0.f, 0.f, 0.f}, {0.f, 0.f, 1.f}}, Registry).has_value()) << "away from the scene";
    EXPECT_FALSE(Tree.Raycast(Ray{{5.f, 0.f, 0.f}, {0.f, 0.f, -1.f}}, Registry).has_value()) << "between the two boxes";
}

TEST_F(OctreeTest, RaycastRespectsTheMaximumDistance) {
    MakeBox({0.f, 0.f, -5.f});
    MakeBox({0.f, 0.f, 5.f});
    Tree.Init(Registry, 6);
    EXPECT_FALSE(Tree.Raycast(Ray{glm::vec3{0.f}, {0.f, 0.f, -1.f}, 4.f}, Registry).has_value());
    EXPECT_TRUE(Tree.Raycast(Ray{glm::vec3{0.f}, {0.f, 0.f, -1.f}, 5.f}, Registry).has_value());
}

TEST_F(OctreeTest, RaycastFollowsMovedEntities) {
    const auto entity{MakeBox({0.f, 0.f, -5.f})};
    MakeBox({20.f, 20.f, 20.f});
    Tree.Init(Registry, 6);

    Move(entity, {15.f, 0.f, -5.f});

    EXPECT_FALSE(Tree.Raycast(Ray{{0.f, 0.f, 0.f}, {0.f, 0.f, -1.f}}, Registry).has_value());
    const auto hit{Tree.Raycast(Ray{{15.f, 0.f, 0.f}, {0.f, 0.f, -1.f}}, Registry)};
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->Entity, entity);
}

TEST_F(OctreeTest, RaycastIgnoresDestroyedEntities) {
    const auto entity{MakeBox({0.f, 0.f, -5.f})};
    MakeBox({5.f, 5.f, 5.f});
    Tree.Init(Registry, 6);
    Registry.destroy(entity);
    EXPECT_FALSE(Tree.Raycast(Ray{{0.f, 0.f, 0.f}, {0.f, 0.f, -1.f}}, Registry).has_value());
}

TEST_F(OctreeTest, RaycastSkipsTheEntitiesThatAreNotAccepted) {
    const auto front{MakeBox({0.f, 0.f, -5.f})};
    const auto back{MakeBox({0.f, 0.f, -15.f})};
    Tree.Init(Registry, 6);
    constexpr Ray ray{{0.f, 0.f, 0.f}, {0.f, 0.f, -1.f}};
    const auto hit{Tree.Raycast(ray, Registry, [front](const entt::entity entity) { return entity != front; })};
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->Entity, back);
    EXPECT_FALSE(Tree.Raycast(ray, Registry, [](entt::entity) { return false; }).has_value());
}

TEST_F(OctreeTest, RaycastMatchesATestOfEveryEntity) {
    std::mt19937 random{99};
    std::uniform_real_distribution<float> position{-50.f, 50.f};
    std::uniform_real_distribution<float> size{0.1f, 5.f};
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 200; ++i) {
        entities.push_back(MakeBox({position(random), position(random), position(random)}, size(random)));
    }
    Tree.Init(Registry, 6);

    int hits{0};
    for (int i{0}; i < 500; ++i) {
        const Ray ray{{position(random), position(random), position(random)},
                      glm::normalize(glm::vec3{position(random), position(random), position(random)}), 200.f};
        float closest{ray.MaxDistance};
        bool expectedHit{false};
        for (const auto entity : entities) {
            const auto distance{Raycaster::IntersectBox(ray, CoordUtils::ComputeWorldSpaceBox(entity, Registry))};
            if (distance && *distance <= closest) {
                closest = *distance;
                expectedHit = true;
            }
        }

        const auto hit{Tree.Raycast(ray, Registry)};
        ASSERT_EQ(hit.has_value(), expectedHit);
        if (hit) {
            EXPECT_NEAR(hit->Distance, closest, 1e-3f);
            ++hits;
        }
    }
    EXPECT_GT(hits, 50) << "the test is only meaningful when a good number of rays hit something";
}

TEST_F(OctreeTest, QueryFrustumReturnsEverythingWhenTheSceneIsInside) {
    const auto a{MakeBox({-5.f, 0.f, 0.f})};
    const auto b{MakeBox({5.f, 0.f, 0.f})};
    Tree.Init(Registry, 6);
    EXPECT_THAT(Tree.QueryFrustum(MakeBoxFrustum(Box{glm::vec3{-100.f}, glm::vec3{100.f}})), UnorderedElementsAre(a, b));
}

TEST_F(OctreeTest, QueryFrustumReturnsNothingWhenTheSceneIsOutside) {
    MakeBox({-5.f, 0.f, 0.f});
    MakeBox({5.f, 0.f, 0.f});
    Tree.Init(Registry, 6);
    EXPECT_THAT(Tree.QueryFrustum(MakeBoxFrustum(Box{glm::vec3{50.f}, glm::vec3{100.f}})), IsEmpty());
}

TEST_F(OctreeTest, QueryFrustumSkipsFarOctants) {
    const auto left{MakeBox({-50.f, -50.f, -50.f})};
    const auto right{MakeBox({50.f, 50.f, 50.f})};
    Tree.Init(Registry, 6);
    EXPECT_THAT(Tree.QueryFrustum(MakeBoxFrustum(Box{glm::vec3{-60.f}, glm::vec3{-40.f}})), UnorderedElementsAre(left));
    EXPECT_THAT(Tree.QueryFrustum(MakeBoxFrustum(Box{glm::vec3{40.f}, glm::vec3{60.f}})), UnorderedElementsAre(right));
}

TEST_F(OctreeTest, QueryFrustumNeverMissesAVisibleEntity) {
    std::mt19937 random{5};
    std::uniform_real_distribution<float> position{-50.f, 50.f};
    std::uniform_real_distribution<float> size{0.1f, 5.f};
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 200; ++i) {
        entities.push_back(MakeBox({position(random), position(random), position(random)}, size(random)));
    }
    Tree.Init(Registry, 6);

    for (int i{0}; i < 100; ++i) {
        const auto frustum{MakeBoxFrustum(Box::FromCenterHalfExtents({position(random), position(random), position(random)}, glm::vec3{15.f}))};
        auto result{Tree.QueryFrustum(frustum)};
        std::ranges::sort(result);
        EXPECT_EQ(std::ranges::adjacent_find(result), result.end()) << "no entity may be returned twice";
        for (const auto entity : entities) {
            if (FrustumUtils::IntersectsFrustum(CoordUtils::ComputeWorldSpaceBox(entity, Registry), frustum)) {
                EXPECT_TRUE(std::ranges::binary_search(result, entity));
            }
        }
    }
}

TEST_F(OctreeTest, UpdateMovesAnEntityToItsNewOctant) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 40; ++i) {
        entities.push_back(MakeBox(i % 2 == 0 ? glm::vec3{-8.f} : glm::vec3{8.f, -8.f, -8.f}));
    }
    MakeBox({8.f, 8.f, 8.f});
    Tree.Init(Registry, 1);
    ASSERT_EQ(&NodeOf(entities[0]), Tree.GetRootNode()->Children[0]);

    Move(entities[0], {8.f, -8.f, -8.f});

    EXPECT_EQ(&NodeOf(entities[0]), Tree.GetRootNode()->Children[1]);
}

TEST_F(OctreeTest, AMovementWithinTheCellDoesNotChangeNode) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 100; ++i) {
        const auto x{i % 2};
        const auto y{i % 4 / 2};
        entities.push_back(MakeBox({static_cast<float>(x) * 64.f, static_cast<float>(y) * 64.f, 0.f}, 0.5f));
    }
    Tree.Init(Registry, 1);
    const auto* const node{&NodeOf(entities[0])};
    ASSERT_NE(node, Tree.GetRootNode());
    Move(entities[0], {1.f, 2.f, 0.f});
    EXPECT_EQ(&NodeOf(entities[0]), node);
    // But it is found in its new place.
    const auto hit{Tree.Raycast(Ray{{1.f, 10.f, 0.f}, {0.f, -1.f, 0.f}}, Registry)};
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->Entity, entities[0]);
    EXPECT_NEAR(hit->Point.y, 2.5f, 1e-4f);
}

TEST_F(OctreeTest, AnEntityThatGrowsMovesToALargerNode) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 100; ++i) {
        const auto column{i % 10};
        const auto row{i / 10};
        entities.push_back(MakeBox({static_cast<float>(column) * 10.f, 0.f, static_cast<float>(row) * 10.f}, 0.5f));
    }
    Tree.Init(Registry, 8);
    const float before{NodeOf(entities[50]).HalfWidth};
    Registry.get<WorldTransform>(entities[50]).Value.Scale = glm::vec3{50.f};
    Tree.Update(entities[50], Registry);
    EXPECT_GE(NodeOf(entities[50]).HalfWidth, 25.f);
    ExpectConsistent(entities);
    Registry.get<WorldTransform>(entities[50]).Value.Scale = glm::vec3{1.f};
    Tree.Update(entities[50], Registry);
    EXPECT_LE(NodeOf(entities[50]).HalfWidth, before * 2.f);
    ExpectConsistent(entities);
}

TEST_F(OctreeTest, ManyEntitiesCanBeUpdatedTogether) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 500; ++i) {
        const auto column{i % 25};
        const auto row{i / 25};
        entities.push_back(MakeBox({static_cast<float>(column), static_cast<float>(row), 0.f}));
    }
    const auto notInTheTree{Registry.create()};
    Tree.Init(Registry, 8);
    for (const auto entity : entities) {
        Registry.get<WorldTransform>(entity).Value.Position *= 7.f;
    }
    auto updated{entities};
    updated.push_back(notInTheTree);
    updated.push_back(entities.front());// twice
    std::vector<Box> bounds{};
    bounds.reserve(updated.size());
    for (const auto entity : updated) {
        bounds.push_back(entity == notInTheTree ? Box{} : CoordUtils::ComputeWorldSpaceBox(entity, Registry));
    }
    Tree.Update(updated, bounds, Registry);
    ExpectConsistent(entities);
}

// The tree must be able to grow towards every octant.
class OctreeExpansion : public OctreeTest, public testing::WithParamInterface<int> {};

TEST_P(OctreeExpansion, GrowsTowardsAnEntityLeavingTheRoot) {
    const auto moving{MakeBox({3.f, 3.f, 3.f})};
    const auto still{MakeBox({-3.f, -3.f, -3.f})};
    const auto center{MakeBox({0.f, 0.f, 0.f})};
    Tree.Init(Registry, 6);

    const int octant{GetParam()};
    Move(moving, {(octant & 1) ? 70.f : -70.f, (octant & 2) ? 70.f : -70.f, (octant & 4) ? 70.f : -70.f});

    ExpectConsistent({moving, still, center});
    EXPECT_TRUE(CellOf(*Tree.GetRootNode()).Contains(Box{Registry.get<WorldTransform>(moving).Value.Position, Registry.get<WorldTransform>(moving).Value.Position}));
}

INSTANTIATE_TEST_SUITE_P(AllOctants, OctreeExpansion, testing::Range(0, 8));

TEST_F(OctreeTest, ShrinksWhenEveryEntityIsBackInOneOctant) {
    const auto moving{MakeBox({3.f, 3.f, 3.f})};
    const auto still{MakeBox({-3.f, -3.f, -3.f})};
    const auto center{MakeBox({0.f, 0.f, 0.f})};
    Tree.Init(Registry, 6);
    const auto initialHalfWidth{Tree.GetRootNode()->HalfWidth};

    Move(moving, {500.f, 500.f, 500.f});
    const auto expandedHalfWidth{Tree.GetRootNode()->HalfWidth};
    EXPECT_GT(expandedHalfWidth, initialHalfWidth);

    // The root shrinks by one level per update.
    for (int i{0}; i < 20; ++i) {
        Move(moving, {3.f, 3.f, 3.f});
    }
    EXPECT_NEAR(Tree.GetRootNode()->HalfWidth, initialHalfWidth, 1e-3f);
    ExpectConsistent({moving, still, center});
}

TEST_F(OctreeTest, StaysConsistentThroughManyRandomMoves) {
    std::mt19937 random{2024};
    std::uniform_real_distribution<float> position{-100.f, 100.f};
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 30; ++i) {
        entities.push_back(MakeBox({position(random) * 0.1f, position(random) * 0.1f, position(random) * 0.1f}));
    }
    Tree.Init(Registry, 4);

    for (int step{0}; step < 300; ++step) {
        Move(entities[random() % entities.size()], {position(random), position(random), position(random)});
        ASSERT_NO_FATAL_FAILURE(ExpectConsistent(entities)) << "after step " << step;
        ASSERT_FALSE(HasFailure()) << "after step " << step;
    }
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), UnorderedElementsAreArray(entities));
}

TEST_F(OctreeTest, RepeatedUpdatesRespectTheMaximumDepth) {
    std::vector<entt::entity> entities{MakeBox({100.f, 100.f, 100.f}, 1.f)};
    for (int i{0}; i < 60; ++i) {
        entities.push_back(MakeBox(glm::vec3{-99.f + 0.001f * static_cast<float>(i)}, 0.f));
    }
    Tree.Init(Registry, 5);
    for (int step{0}; step < 20; ++step) {
        for (const auto entity : entities) {
            Tree.Update(entity, Registry);
            ASSERT_LE(Depth(NodeOf(entity)), 5);
        }
    }
    ExpectConsistent(entities);
}

TEST_F(OctreeTest, CellsDoNotGetSmallerWhenTheTreeExpands) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 100; ++i) {
        entities.push_back(MakeBox({static_cast<float>(i) * 0.01f, 0.f, 0.f}, 0.0001f));
    }
    entities.push_back(MakeBox({64.f, 64.f, 64.f}, 1.f));
    Tree.Init(Registry, 4);
    const float smallest{Tree.GetRootNode()->HalfWidth / 16.f};
    Move(entities.back(), {5000.f, 0.f, 0.f});
    for (int step{0}; step < 10; ++step) {
        for (std::size_t i{0}; i < 100; ++i) {
            Move(entities[i], {static_cast<float>(i) * 0.02f, static_cast<float>(step), 0.f});
            ASSERT_GE(NodeOf(entities[i]).HalfWidth, smallest * 0.999f);
        }
    }
    ExpectConsistent(entities);
}

TEST_F(OctreeTest, RootOfAFlatSceneHasVolumeOnEveryAxis) {
    const auto quad{Registry.create()};
    Registry.emplace<BoundingBox>(quad, Box{{-10.f, 0.f, -10.f}, {10.f, 0.f, 10.f}});
    Registry.emplace<WorldTransform>(quad);
    Tree.Init(Registry, 6);
    EXPECT_GT(Tree.GetRootNode()->HalfWidth, 0.f);

    // It used to expand forever.
    Move(quad, {0.f, 500.f, 0.f});
    ExpectConsistent({quad});
}

TEST_F(OctreeTest, AnInvalidEntityStaysInTheRootWhenItIsSplit) {
    std::vector<entt::entity> entities{MakeBox({0.f, 0.f, 0.f}), MakeBox({50.f, 50.f, 50.f})};
    Tree.Init(Registry, 8);
    Move(entities[0], {1e30f, 0.f, 0.f});
    for (int i{0}; i < 100; ++i) {
        const auto column{i % 10};
        const auto row{i / 10};
        entities.push_back(MakeBox({static_cast<float>(column) * 5.f, 0.f, static_cast<float>(row) * 5.f}));
        Tree.Insert(entities.back(), Registry);
    }
    EXPECT_GT(NodeCount(), 1u);
    EXPECT_EQ(&NodeOf(entities[0]), Tree.GetRootNode());
}

class OctreeInvalidBoxes : public OctreeTest, public testing::WithParamInterface<float> {};

TEST_P(OctreeInvalidBoxes, DoNotExpandTheTreeForever) {
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 40; ++i) {
        entities.push_back(MakeBox({static_cast<float>(i), 0.f, 0.f}));
    }
    Tree.Init(Registry, 6);
    const float halfWidth{Tree.GetRootNode()->HalfWidth};

    Move(entities[0], {GetParam(), 0.f, 0.f});
    EXPECT_FLOAT_EQ(Tree.GetRootNode()->HalfWidth, halfWidth);
    EXPECT_EQ(&NodeOf(entities[0]), Tree.GetRootNode());
    Move(entities[0], {0.f, GetParam(), 0.f});

    // The others keep working, also when the tree expands.
    Move(entities[1], {500.f, 0.f, 0.f});
    EXPECT_EQ(&NodeOf(entities[0]), Tree.GetRootNode());
    const auto hit{Tree.Raycast(Ray{{500.f, 10.f, 0.f}, {0.f, -1.f, 0.f}}, Registry)};
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->Entity, entities[1]);

    // It can come back.
    Move(entities[0], {1.f, 1.f, 1.f});
    ExpectConsistent(entities);
}

INSTANTIATE_TEST_SUITE_P(Values, OctreeInvalidBoxes,
                         testing::Values(std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                                         -std::numeric_limits<float>::infinity(), 1e30f));

TEST_F(OctreeTest, AnInvalidEntityCanBeInTheSceneFromTheStart) {
    const auto invalid{MakeBox({std::numeric_limits<float>::quiet_NaN(), 0.f, 0.f})};
    const auto valid{MakeBox({3.f, 0.f, 0.f})};
    Tree.Init(Registry, 6);
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->Center, glm::vec3(3.f, 0.f, 0.f), 1e-5f);
    Move(invalid, {0.f, 0.f, 0.f});
    ExpectConsistent({invalid, valid});
}

// The tree after a long life must give the same answers as a test of every entity.
class OctreeQueries : public OctreeTest, public testing::WithParamInterface<int> {};

TEST_P(OctreeQueries, MatchATestOfEveryEntityAfterManyChanges) {
    std::mt19937 random{static_cast<unsigned>(GetParam())};
    std::uniform_real_distribution<float> position{-100.f, 100.f};
    std::uniform_real_distribution<float> logSize{-3.f, 3.f};
    std::vector<entt::entity> entities{};
    const auto makeRandom{[&] { return MakeBox({position(random), position(random) * 0.2f, position(random)}, std::exp(logSize(random))); }};
    for (int i{0}; i < 400; ++i) {
        entities.push_back(makeRandom());
    }
    Tree.Init(Registry, 9);

    for (int step{0}; step < 6000; ++step) {
        const auto index{random() % entities.size()};
        switch (random() % 8) {
            case 0:
                entities.push_back(makeRandom());
                Tree.Insert(entities.back(), Registry);
                break;
            case 1:
                Tree.Remove(entities[index], Registry);
                Registry.destroy(entities[index]);
                entities[index] = entities.back();
                entities.pop_back();
                break;
            case 2:
                // Far away: the tree expands, and shrinks when it comes back.
                Move(entities[index], glm::vec3{position(random), position(random), position(random)} * 20.f);
                break;
            case 3:
                Registry.get<WorldTransform>(entities[index]).Value.Scale = glm::vec3{std::exp(logSize(random) * 0.5f)};
                Tree.Update(entities[index], Registry);
                break;
            default:
                Move(entities[index], Registry.get<WorldTransform>(entities[index]).Value.Position + glm::vec3{position(random), position(random), position(random)} * 0.05f);
                break;
        }
    }
    ASSERT_NO_FATAL_FAILURE(ExpectConsistent(entities));

    int raysThatHit{0};
    for (int i{0}; i < 300; ++i) {
        const Box box{Box::FromCenterHalfExtents({position(random), position(random) * 0.2f, position(random)}, glm::vec3{std::exp(logSize(random))})};
        const auto frustum{MakeBoxFrustum(box)};
        std::vector<entt::entity> expected{};
        std::ranges::copy_if(entities, std::back_inserter(expected), [&](const entt::entity entity) {
            return FrustumUtils::IntersectsFrustum(CoordUtils::ComputeWorldSpaceBox(entity, Registry), frustum);
        });
        ASSERT_THAT(Tree.QueryFrustum(frustum), UnorderedElementsAreArray(expected)) << "exactly the entities in the box, not only candidates";

        const Ray ray{{position(random), position(random), position(random)}, glm::normalize(glm::vec3{position(random), position(random), position(random)}), 400.f};
        float closest{ray.MaxDistance};
        bool isHit{false};
        for (const auto entity : entities) {
            const auto distance{Raycaster::IntersectBox(ray, CoordUtils::ComputeWorldSpaceBox(entity, Registry))};
            if (distance && *distance <= closest) {
                closest = *distance;
                isHit = true;
            }
        }
        const auto hit{Tree.Raycast(ray, Registry)};
        ASSERT_EQ(hit.has_value(), isHit);
        if (hit) {
            ASSERT_FLOAT_EQ(hit->Distance, closest);
            ++raysThatHit;
        }
    }
    EXPECT_GT(raysThatHit, 30);
}

INSTANTIATE_TEST_SUITE_P(Seeds, OctreeQueries, testing::Range(0, 6));
