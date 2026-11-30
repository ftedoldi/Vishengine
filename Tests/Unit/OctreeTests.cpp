#include "Support/GlmTesting.h"

#include "Components/BoundingBox.h"
#include "Components/OctreeLocation.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "DataStructures/Octree.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <functional>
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

    static Box NodeBox(const OC::Node& node) { return Box::FromCenterHalfWidth(node.Center, node.HalfWidth); }

    // Checks everything that must always hold, whatever happened to the tree.
    void ExpectConsistent(const std::vector<entt::entity>& entities) {
        const auto* const root{Tree.GetRootNode()};
        ASSERT_NE(root, nullptr);
        EXPECT_EQ(root->Parent, nullptr);

        std::map<entt::entity, std::vector<const OC::Node*>> nodesOfEntity{};
        const std::function<void(const OC::Node&)> visit{[&](const OC::Node& node) {
            for (const auto entity : node.Entities) {
                nodesOfEntity[entity].push_back(&node);
            }
            for (const auto& child : node.Children) {
                if (child) {
                    EXPECT_EQ(child->Parent, &node);
                    EXPECT_VEC3_NEAR(child->HalfWidth, node.HalfWidth * 0.5f, 1e-3f);
                    visit(*child);
                }
            }
        }};
        visit(*root);

        EXPECT_EQ(nodesOfEntity.size(), entities.size());
        for (const auto entity : entities) {
            ASSERT_EQ(nodesOfEntity[entity].size(), 1u) << "an entity must be stored in exactly one node";
            EXPECT_EQ(nodesOfEntity[entity].front(), &NodeOf(entity)) << "OctreeLocation must point to the node storing the entity";

            const auto entityBox{CoordUtils::ComputeWorldSpaceBox(entity, Registry)};
            const auto nodeBox{NodeBox(NodeOf(entity))};
            constexpr glm::vec3 tolerance{1e-3f};
            EXPECT_TRUE(Box(nodeBox.Min - tolerance, nodeBox.Max + tolerance).Contains(entityBox))
                    << "the entity sticks out of the node that stores it";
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
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->HalfWidth, glm::vec3{10.f}, 0.f);
    EXPECT_THAT(Tree.QueryFrustum(Frustum{}), IsEmpty());
    EXPECT_FALSE(Tree.Raycast(Ray{}, Registry).has_value());
}

TEST_F(OctreeTest, RootFitsTheScene) {
    MakeBox({-10.f, 0.f, 0.f}, 1.f);
    MakeBox({20.f, 6.f, -4.f}, 1.f);
    Tree.Init(Registry, 6);
    const auto rootBox{NodeBox(*Tree.GetRootNode())};
    EXPECT_VEC3_NEAR(rootBox.Min, glm::vec3(-11.f, -1.f, -5.f), 1e-4f);
    EXPECT_VEC3_NEAR(rootBox.Max, glm::vec3(21.f, 7.f, 1.f), 1e-4f);
}

TEST_F(OctreeTest, RootTakesTheWorldTransformIntoAccount) {
    const auto entity{MakeBox({5.f, 0.f, 0.f}, 1.f)};
    Registry.get<WorldTransform>(entity).Value.Scale = 3.f;
    Tree.Init(Registry, 6);
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->Center, glm::vec3(5.f, 0.f, 0.f), 1e-4f);
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->HalfWidth, glm::vec3{3.f}, 1e-4f);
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

TEST_F(OctreeTest, AnEntityAcrossTheCenterIsStoredInTheRoot) {
    const auto center{MakeBox({0.f, 0.f, 0.f})};
    MakeBox({-10.f, -10.f, -10.f});
    MakeBox({10.f, 10.f, 10.f});
    Tree.Init(Registry, 6);
    EXPECT_EQ(&NodeOf(center), Tree.GetRootNode());
}

TEST_F(OctreeTest, EntitiesInDifferentOctantsAreStoredInDifferentNodes) {
    std::vector<entt::entity> entities{};
    for (int octant{0}; octant < 8; ++octant) {
        entities.push_back(MakeBox({(octant & 1) ? 8.f : -8.f, (octant & 2) ? 8.f : -8.f, (octant & 4) ? 8.f : -8.f}));
    }
    Tree.Init(Registry, 1);
    for (int octant{0}; octant < 8; ++octant) {
        EXPECT_EQ(&NodeOf(entities[octant]), Tree.GetRootNode()->Children[octant].get());
    }
}

TEST_F(OctreeTest, ZeroMaxDepthKeepsEverythingInTheRoot) {
    const auto a{MakeBox({-10.f, -10.f, -10.f}, 0.1f)};
    const auto b{MakeBox({10.f, 10.f, 10.f}, 0.1f)};
    Tree.Init(Registry, 0);
    EXPECT_THAT(Tree.GetRootNode()->Entities, UnorderedElementsAre(a, b));
    EXPECT_EQ(Tree.GetRootNode()->Children[0], nullptr);
}

TEST_F(OctreeTest, InsertionStopsAtTheMaximumDepth) {
    const auto tiny{MakeBox({-99.f, -99.f, -99.f}, 0.0001f)};
    MakeBox({100.f, 100.f, 100.f}, 0.0001f);
    Tree.Init(Registry, 3);
    EXPECT_EQ(Depth(NodeOf(tiny)), 3);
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
            float distance{};
            if (Raycaster::IntersectBox(ray, CoordUtils::ComputeWorldSpaceBox(entity, Registry), distance) && distance <= closest) {
                closest = distance;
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
        const auto frustum{MakeBoxFrustum(Box::FromCenterHalfWidth({position(random), position(random), position(random)}, glm::vec3{15.f}))};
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
    const auto entity{MakeBox({-8.f, -8.f, -8.f})};
    const auto other{MakeBox({8.f, 8.f, 8.f})};
    const auto center{MakeBox({0.f, 0.f, 0.f})};
    Tree.Init(Registry, 1);
    ASSERT_EQ(&NodeOf(entity), Tree.GetRootNode()->Children[0].get());

    Move(entity, {8.f, -8.f, -8.f});

    EXPECT_EQ(&NodeOf(entity), Tree.GetRootNode()->Children[1].get());
    ExpectConsistent({entity, other, center});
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
    EXPECT_TRUE(NodeBox(*Tree.GetRootNode()).Contains(CoordUtils::ComputeWorldSpaceBox(moving, Registry)));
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
    EXPECT_GT(expandedHalfWidth.x, initialHalfWidth.x);

    // The root shrinks by one level per update.
    for (int i{0}; i < 20; ++i) {
        Move(moving, {3.f, 3.f, 3.f});
    }
    EXPECT_VEC3_NEAR(Tree.GetRootNode()->HalfWidth, initialHalfWidth, 1e-3f);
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
    const auto tiny{MakeBox({-99.f, -99.f, -99.f}, 0.0001f)};
    MakeBox({100.f, 100.f, 100.f}, 1.f);
    MakeBox({0.f, 0.f, 0.f}, 1.f);
    Tree.Init(Registry, 3);
    ASSERT_EQ(Depth(NodeOf(tiny)), 3);

    for (int i{0}; i < 20; ++i) {
        Tree.Update(tiny, Registry);
        ASSERT_LE(Depth(NodeOf(tiny)), 3);
    }
}

TEST_F(OctreeTest, UpdatesOfAZeroSizedEntityRespectTheMaximumDepth) {
    const auto point{MakeBox({-99.f, -99.f, -99.f}, 0.f)};
    MakeBox({100.f, 100.f, 100.f}, 1.f);
    Tree.Init(Registry, 6);
    for (int i{0}; i < 20; ++i) {
        Tree.Update(point, Registry);
        ASSERT_LE(Depth(NodeOf(point)), 6);
    }
}

TEST_F(OctreeTest, UpdatesDoNotDeepenAnExpandedTree) {
    const auto entity{MakeBox({0.f, 0.f, 0.f}, 1.f)};
    const auto tiny{MakeBox({0.5f, 0.5f, 0.5f}, 0.0001f)};
    Tree.Init(Registry, 3);
    Move(entity, {200.f, 0.f, 0.f});
    // Every expansion adds a level above the existing nodes.
    const int depthAfterExpansion{Depth(NodeOf(tiny))};
    ASSERT_GT(depthAfterExpansion, 3);
    for (int i{0}; i < 20; ++i) {
        Move(tiny, glm::vec3{0.5f + 0.01f * static_cast<float>(i)});
        ASSERT_LE(Depth(NodeOf(tiny)), depthAfterExpansion);
    }
    ExpectConsistent({entity, tiny});
}

TEST_F(OctreeTest, RootOfAFlatSceneHasVolumeOnEveryAxis) {
    const auto quad{Registry.create()};
    Registry.emplace<BoundingBox>(quad, Box{{-10.f, 0.f, -10.f}, {10.f, 0.f, 10.f}});
    Registry.emplace<WorldTransform>(quad);
    Tree.Init(Registry, 6);
    EXPECT_GT(Tree.GetRootNode()->HalfWidth.y, 0.f);

    // It used to expand forever.
    Move(quad, {0.f, 500.f, 0.f});
    ExpectConsistent({quad});
}

TEST_F(OctreeTest, EntitiesWithAnInvalidBoxDoNotExpandTheTreeForever) {
    const auto entity{MakeBox({0.f, 0.f, 0.f})};
    const auto other{MakeBox({5.f, 5.f, 5.f})};
    Tree.Init(Registry, 6);
    for (const float value : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        Move(entity, {value, 0.f, 0.f});
        Move(entity, {1.f, 1.f, 1.f});
        ExpectConsistent({entity, other});
    }
}
