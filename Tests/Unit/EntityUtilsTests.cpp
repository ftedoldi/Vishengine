#include "Support/SceneTesting.h"

#include "Core/EntityUtils.h"
#include "Editor/EditorSelection.h"
#include "Events/GameEvents.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <vector>

using SceneTesting::AddMeshEntity;
using SceneTesting::MakeNode;
using testing::ElementsAre;
using testing::IsEmpty;
using testing::UnorderedElementsAre;

namespace {

class EntityUtilsTest : public testing::Test {
protected:
    void SetUp() override {
        Dispatcher.sink<GameEvents::EntityBeginDeletion>().connect<&EntityUtilsTest::OnDeletion>(this);
    }

    void OnDeletion(const GameEvents::EntityBeginDeletion& event) {
        EXPECT_TRUE(Registry.valid(event.Entity)) << "the event must be triggered before the entity is destroyed";
        Deleted.push_back(event.Entity);
    }

    void Destroy(const entt::entity entity) { EntityUtils::DestroyHierarchy(Registry, Dispatcher, entity); }

    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
    std::vector<entt::entity> Deleted{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// EntityUtils::DestroyHierarchy
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(EntityUtilsTest, DestroysALoneEntity) {
    const auto entity{MakeNode(Registry)};
    Destroy(entity);
    EXPECT_FALSE(Registry.valid(entity));
    EXPECT_THAT(Deleted, ElementsAre(entity));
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
    EXPECT_THAT(Deleted, UnorderedElementsAre(root, child, grandchild, rootMesh, grandchildMesh));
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
    EXPECT_THAT(Deleted, IsEmpty());
}

TEST_F(EntityUtilsTest, HandlesAParentThatNoLongerExists) {
    const auto parent{MakeNode(Registry)};
    const auto child{MakeNode(Registry, Transform{}, parent)};
    Registry.destroy(parent);
    Destroy(child);
    EXPECT_FALSE(Registry.valid(child));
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
