#include "Components/Relationship.h"
#include "Coordinates/Transform.h"
#include "Editor/Components/SelectedTag.h"
#include "Support/SceneTesting.h"

#include "Components/DeadTag.h"
#include "Core/EntityUtils.h"
#include "Editor/EditorSelection.h"
#include "Systems/DestroyDeadSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

using SceneTesting::AddMeshEntity;
using SceneTesting::MakeNode;
using testing::ElementsAre;

namespace {

class EntityUtilsTest : public testing::Test {
protected:
    void Destroy(const entt::entity entity) { EntityUtils::DestroyHierarchy(Registry, entity); }

    entt::registry Registry{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// EntityUtils::DestroyHierarchy
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(EntityUtilsTest, DestroysALoneEntity) {
    const auto entity{MakeNode(Registry)};
    Destroy(entity);
    EXPECT_FALSE(Registry.valid(entity));
}

TEST_F(EntityUtilsTest, DestroysAnEntityWithoutRelationship) {
    const auto entity{Registry.create()};
    Destroy(entity);
    EXPECT_FALSE(Registry.valid(entity));
}

TEST_F(EntityUtilsTest, DestroysTheWholeSubtreeAndItsMeshes) {
    const auto root{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, root)};
    const auto grandchild{MakeNode(Registry, Transform{}, child)};
    const auto rootMesh{AddMeshEntity(Registry, root)};
    const auto grandchildMesh{AddMeshEntity(Registry, grandchild)};
    const auto unrelated{MakeNode(Registry)};

    Destroy(root);

    for (const auto entity : {root, child, grandchild, rootMesh, grandchildMesh}) {
        EXPECT_FALSE(Registry.valid(entity));
    }
    EXPECT_TRUE(Registry.valid(unrelated));
}

TEST_F(EntityUtilsTest, DetachesFromTheParent) {
    const auto parent{MakeNode(Registry)};
    const auto first{MakeNode(Registry, Transform{}, parent)};
    const auto second{MakeNode(Registry, Transform{}, parent)};

    Destroy(first);

    EXPECT_TRUE(Registry.valid(parent));
    EXPECT_THAT(Registry.get<Relationship>(parent).Children, ElementsAre(second));
}

TEST_F(EntityUtilsTest, IgnoresInvalidEntities) {
    const auto entity{MakeNode(Registry)};
    Registry.destroy(entity);
    Destroy(entity);
    Destroy(entt::null);
    EXPECT_FALSE(Registry.valid(entity));
}

TEST_F(EntityUtilsTest, HandlesAParentThatNoLongerExists) {
    const auto parent{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    Registry.destroy(parent);
    Destroy(child);
    EXPECT_FALSE(Registry.valid(child));
}

TEST_F(EntityUtilsTest, IgnoresChildrenAndMeshesThatNoLongerExist) {
    const auto parent{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    const auto mesh{AddMeshEntity(Registry, parent)};
    Registry.destroy(child);
    Registry.destroy(mesh);
    Destroy(parent);
    EXPECT_FALSE(Registry.valid(parent));
}

// ---------------------------------------------------------------------------------------------------------------------
// DestroyDeadSystem
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(EntityUtilsTest, DeadEntitiesAreDestroyedWithTheirSubtree) {
    const auto parent{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    const auto mesh{AddMeshEntity(Registry, child)};
    const auto other{MakeNode(Registry)};
    Registry.emplace<DeadTag>(parent);
    DestroyDeadSystem::Update(Registry);
    for (const auto entity : {parent, child, mesh}) {
        EXPECT_FALSE(Registry.valid(entity));
    }
    EXPECT_TRUE(Registry.valid(other));
}

TEST_F(EntityUtilsTest, ADeadEntityInTheSubtreeOfAnotherOneIsDestroyedOnce) {
    const auto parent{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    // In both orders.
    const auto otherParent{MakeNode(Registry)};
    const auto otherChild{MakeNode(Registry, Transform{}, otherParent)};
    for (const auto entity : {parent, child, otherChild, otherParent}) {
        Registry.emplace<DeadTag>(entity);
    }
    DestroyDeadSystem::Update(Registry);
    for (const auto entity : {parent, child, otherChild, otherParent}) {
        EXPECT_FALSE(Registry.valid(entity));
    }
}

TEST_F(EntityUtilsTest, NothingIsDestroyedWithoutDeadEntities) {
    const auto entity{MakeNode(Registry)};
    DestroyDeadSystem::Update(Registry);
    EXPECT_TRUE(Registry.valid(entity));
}

// ---------------------------------------------------------------------------------------------------------------------
// EditorSelection
// ---------------------------------------------------------------------------------------------------------------------

TEST(EditorSelection, NothingIsSelectedInitially) {
    const entt::registry registry{};
    EXPECT_TRUE(EditorSelection::GetSelected(registry) == entt::null);
}

TEST(EditorSelection, SelectsASingleEntity) {
    entt::registry registry{};
    const auto a{registry.create()};
    const auto b{registry.create()};

    EditorSelection::Select(registry, a);
    EXPECT_EQ(EditorSelection::GetSelected(registry), a);
    EXPECT_TRUE(EditorSelection::IsSelected(registry, a));

    EditorSelection::Select(registry, b);
    EXPECT_EQ(EditorSelection::GetSelected(registry), b);
    EXPECT_FALSE(EditorSelection::IsSelected(registry, a));
    EXPECT_EQ(registry.view<SelectedTag>().size(), 1u);
}

TEST(EditorSelection, SelectingTwiceKeepsTheSelection) {
    entt::registry registry{};
    const auto entity{registry.create()};
    EditorSelection::Select(registry, entity);
    EditorSelection::Select(registry, entity);
    EXPECT_EQ(EditorSelection::GetSelected(registry), entity);
}

TEST(EditorSelection, ClearRemovesTheSelection) {
    entt::registry registry{};
    EditorSelection::Select(registry, registry.create());
    EditorSelection::Clear(registry);
    EXPECT_TRUE(EditorSelection::GetSelected(registry) == entt::null);
}

TEST(EditorSelection, SelectingAnInvalidEntityClearsTheSelection) {
    entt::registry registry{};
    const auto destroyed{registry.create()};
    const auto entity{registry.create()};
    EditorSelection::Select(registry, entity);
    registry.destroy(destroyed);
    EditorSelection::Select(registry, destroyed);
    EXPECT_TRUE(EditorSelection::GetSelected(registry) == entt::null);
}

TEST(EditorSelection, DestroyingTheSelectedEntityClearsTheSelection) {
    entt::registry registry{};
    const auto entity{registry.create()};
    EditorSelection::Select(registry, entity);
    registry.destroy(entity);
    EXPECT_TRUE(EditorSelection::GetSelected(registry) == entt::null);
}
