#include "Coordinates/Transform.h"
#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/TransformUtils.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <vector>

using SceneTesting::MakeNode;
using testing::ElementsAre;

namespace {

class TransformUtilsTest : public testing::Test {
protected:
    void Update() { TransformSystem{}.Update(Registry); }

    const Transform& Relative(const entt::entity entity) { return Registry.get<RelativeTransform>(entity).Value; }
    const Transform& World(const entt::entity entity) { return Registry.get<WorldTransform>(entity).Value; }
    bool IsDirty(const entt::entity entity) { return Registry.all_of<TransformDirtyFlag>(entity); }

    entt::registry Registry{};
    const Transform Placed{{1.f, 2.f, 3.f}, glm::angleAxis(0.5f, glm::vec3{0.f, 1.f, 0.f}), 2.f};
};

}

TEST_F(TransformUtilsTest, AddTransformMakesACompleteEntity) {
    const auto entity{Registry.create()};
    TransformUtils::AddTransform(Registry, entity, Placed);
    EXPECT_TRUE((Registry.all_of<RelativeTransform, WorldTransform, Relationship, TransformDirtyFlag>(entity)));
    EXPECT_TRUE(Registry.get<Relationship>(entity).Parent == entt::null);
    Update();
    EXPECT_TRANSFORM_NEAR(World(entity), Placed, 1e-6f);
}

TEST_F(TransformUtilsTest, AddTransformLinksTheParent) {
    const auto parent{Registry.create()};
    const auto child{Registry.create()};
    TransformUtils::AddTransform(Registry, parent, Transform{{10.f, 0.f, 0.f}});
    TransformUtils::AddTransform(Registry, child, Transform{{1.f, 0.f, 0.f}}, parent);
    EXPECT_EQ(Registry.get<Relationship>(child).Parent, parent);
    EXPECT_THAT(Registry.get<Relationship>(parent).Children, ElementsAre(child));
    Update();
    EXPECT_VEC3_NEAR(World(child).Position, glm::vec3(11.f, 0.f, 0.f), 1e-5f);
}

TEST_F(TransformUtilsTest, AddTransformKeepsTheExistingOne) {
    const auto parent{MakeNode(Registry)};
    const auto entity{MakeNode(Registry, Placed, parent)};
    TransformUtils::AddTransform(Registry, entity, Transform{});
    EXPECT_TRANSFORM_NEAR(Relative(entity), Placed, 0.f);
    EXPECT_EQ(Registry.get<Relationship>(entity).Parent, parent);
    EXPECT_THAT(Registry.get<Relationship>(parent).Children, ElementsAre(entity));
}

TEST_F(TransformUtilsTest, SetParentMovesAnEntityBetweenTwoParents) {
    const auto oldParent{MakeNode(Registry, Transform{{10.f, 0.f, 0.f}})};
    const auto newParent{MakeNode(Registry, Transform{{0.f, 20.f, 0.f}})};
    const auto child{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}}, oldParent)};
    Update();
    EXPECT_TRUE(TransformUtils::SetParent(Registry, child, newParent));
    EXPECT_TRUE(Registry.get<Relationship>(oldParent).Children.empty());
    EXPECT_THAT(Registry.get<Relationship>(newParent).Children, ElementsAre(child));
    EXPECT_TRUE(Registry.get<Relationship>(child).Parent == newParent);
    Update();
    EXPECT_VEC3_NEAR(World(child).Position, glm::vec3(1.f, 20.f, 0.f), 1e-6f) << "its transform is relative to the new parent";
}

TEST_F(TransformUtilsTest, SetParentToNoneMakesARoot) {
    const auto parent{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    EXPECT_TRUE(TransformUtils::SetParent(Registry, child, entt::null));
    EXPECT_TRUE(Registry.get<Relationship>(parent).Children.empty());
    EXPECT_TRUE(Registry.get<Relationship>(child).Parent == entt::null);
}

TEST_F(TransformUtilsTest, SetParentToTheSameKeepsTheOrderOfTheChildren) {
    const auto parent{MakeNode(Registry)};
    const auto first{MakeNode(Registry, Transform{}, parent)};
    const auto second{MakeNode(Registry, Transform{}, parent)};
    EXPECT_TRUE(TransformUtils::SetParent(Registry, first, parent));
    EXPECT_THAT(Registry.get<Relationship>(parent).Children, ElementsAre(first, second));
}

TEST_F(TransformUtilsTest, SetParentGivesATransformToWhatHasNone) {
    const auto parent{Registry.create()};
    const auto child{Registry.create()};
    EXPECT_TRUE(TransformUtils::SetParent(Registry, child, parent));
    EXPECT_TRUE((Registry.all_of<RelativeTransform, WorldTransform, Relationship>(parent)));
    EXPECT_TRUE((Registry.all_of<RelativeTransform, WorldTransform, Relationship>(child)));
}

TEST_F(TransformUtilsTest, SetParentDoesNotMakeACircle) {
    const auto grandparent{MakeNode(Registry)};
    const auto parent{MakeNode(Registry, Transform{}, grandparent)};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    EXPECT_FALSE(TransformUtils::SetParent(Registry, grandparent, child));
    EXPECT_FALSE(TransformUtils::SetParent(Registry, child, child));
    EXPECT_TRUE(Registry.get<Relationship>(grandparent).Parent == entt::null);
    EXPECT_TRUE(Registry.get<Relationship>(child).Parent == parent);
}

TEST_F(TransformUtilsTest, SetRelativeTransformIsNoticed) {
    const auto entity{MakeNode(Registry)};
    Update();
    ASSERT_FALSE(IsDirty(entity));
    TransformUtils::SetRelativeTransform(Registry, entity, Placed);
    TransformUtils::SetRelativeTransform(Registry, entity, Placed);
    EXPECT_TRUE(IsDirty(entity));
    Update();
    EXPECT_TRANSFORM_NEAR(World(entity), Placed, 1e-6f);
}

TEST_F(TransformUtilsTest, SetWorldTransformOfARoot) {
    const auto entity{MakeNode(Registry)};
    TransformUtils::SetWorldTransform(Registry, entity, Placed);
    Update();
    EXPECT_TRANSFORM_NEAR(World(entity), Placed, 1e-6f);
}

TEST_F(TransformUtilsTest, SetWorldTransformTakesTheParentIntoAccount) {
    const auto parent{MakeNode(Registry, Transform{{5.f, 0.f, 0.f}, glm::angleAxis(1.f, glm::vec3{1.f, 0.f, 0.f}), 4.f})};
    const auto entity{MakeNode(Registry, Transform{}, parent)};
    Update();
    TransformUtils::SetWorldTransform(Registry, entity, Placed);
    Update();
    EXPECT_TRANSFORM_NEAR(World(entity), Placed, 1e-4f);
}

TEST_F(TransformUtilsTest, SetWorldTransformIgnoresAParentThatNoLongerExists) {
    const auto parent{MakeNode(Registry, Transform{{5.f, 0.f, 0.f}})};
    const auto entity{MakeNode(Registry, Transform{}, parent)};
    Registry.destroy(parent);
    TransformUtils::SetWorldTransform(Registry, entity, Placed);
    EXPECT_TRANSFORM_NEAR(Relative(entity), Placed, 0.f);
}

TEST_F(TransformUtilsTest, SetRelativeTransformsChangesManyEntities) {
    const auto parent{MakeNode(Registry)};
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 100; ++i) {
        entities.push_back(MakeNode(Registry, Transform{}, parent));
    }
    Update();
    // One of them is already marked: it stays marked once.
    TransformUtils::SetRelativeTransform(Registry, entities[3], Placed);

    TransformUtils::SetRelativeTransforms(Registry, entities, [this](const entt::entity entity) {
        return Transform{{static_cast<float>(entt::to_integral(entity)), 0.f, 0.f}};
    });
    for (const auto entity : entities) {
        EXPECT_TRUE(IsDirty(entity));
        EXPECT_FLOAT_EQ(Relative(entity).Position.x, static_cast<float>(entt::to_integral(entity)));
    }
    EXPECT_FALSE(IsDirty(parent)) << "only the given ones";
    Update();
    EXPECT_FLOAT_EQ(World(entities[50]).Position.x, static_cast<float>(entt::to_integral(entities[50])));
}

TEST_F(TransformUtilsTest, SetRelativeTransformsTakesTheEntitiesOfAView) {
    const auto entity{MakeNode(Registry)};
    Registry.emplace<int>(entity);
    MakeNode(Registry);
    Update();
    TransformUtils::SetRelativeTransforms(Registry, Registry.view<const int>(), [this](entt::entity) { return Placed; });
    EXPECT_TRANSFORM_NEAR(Relative(entity), Placed, 0.f);
    EXPECT_EQ(Registry.view<TransformDirtyFlag>().size(), 1u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Scales that are not the same along every axis: the order of the parents counts
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(TransformUtilsTest, StretchedParentsAreFollowedFromTheRootDown) {
    const auto root{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}, glm::angleAxis(0.7f, glm::vec3{0.f, 1.f, 0.f}), {1.f, 3.f, 0.5f}})};
    const auto middle{MakeNode(Registry, Transform{{0.f, 2.f, 1.f}, glm::angleAxis(-0.4f, glm::vec3{1.f, 0.f, 0.f}), {2.f, 1.f, 1.f}}, root)};
    const auto leaf{MakeNode(Registry, Transform{{1.f, 1.f, 1.f}, glm::angleAxis(1.f, glm::vec3{0.f, 0.f, 1.f}), {1.f, 0.2f, 4.f}}, middle)};
    Update();
    for (const auto entity : {root, middle, leaf}) {
        EXPECT_TRANSFORM_NEAR(TransformUtils::ComputeWorldTransform(Registry, entity), World(entity), 1e-5f);
    }
    // A child is at a point of its parent.
    EXPECT_VEC3_NEAR(World(leaf).Position, World(middle).TransformPosition({1.f, 1.f, 1.f}), 1e-5f);
}

TEST_F(TransformUtilsTest, AnEntityGoesWhereItIsPutInAStretchedParent) {
    const auto parent{MakeNode(Registry, Transform{{1.f, 0.f, 0.f}, glm::angleAxis(0.7f, glm::vec3{0.f, 1.f, 0.f}), {1.f, 3.f, 0.5f}})};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    Update();
    const Transform wanted{{4.f, 5.f, 6.f}, glm::angleAxis(1.2f, glm::vec3{1.f, 0.f, 0.f}), {0.5f, 1.f, 2.f}};
    TransformUtils::SetWorldTransform(Registry, child, wanted);
    Update();
    EXPECT_TRANSFORM_NEAR(World(child), wanted, 1e-5f);
}
