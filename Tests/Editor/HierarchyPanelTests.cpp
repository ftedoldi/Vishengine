#include "Support/PanelTest.h"
#include "Support/SceneTesting.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Name.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Editor/EditorSelection.h"
#include "Editor/HierarchyPanel.h"
#include "Events/GameEvents.h"

#include <gmock/gmock.h>

#include <vector>

namespace {

class HierarchyPanelTest : public PanelTest {
protected:
    void SetUp() override { Dispatcher.sink<GameEvents::EntityBeginDeletion>().connect<&HierarchyPanelTest::OnDeletion>(this); }

    void OnDeletion(const GameEvents::EntityBeginDeletion& event) { Deleted.push_back(event.Entity); }

    entt::entity MakeNamed(const char* const name, const entt::entity parent = entt::null) {
        const auto entity{SceneTesting::MakeNode(Registry, Transform{}, parent)};
        Registry.emplace<Name>(entity, name);
        return entity;
    }

    void Start() { Show(Panel); }

    static ImGuiWindow* Tree() { return ImGuiHarness::FindWindowContaining("##HierarchyTree"); }

    // Tree rows are identified by their entity.
    static const void* RowPtr(const entt::entity entity) {
        return reinterpret_cast<const void*>(static_cast<intptr_t>(entt::to_integral(entity)));
    }

    static ImGuiPath RootRow(const entt::entity entity) { return ImGuiPath{Tree()}.Ptr(RowPtr(entity)); }

    // The row of a search result.
    static ImGuiPath ResultRow(const entt::entity entity, const char* const name) {
        return ImGuiPath{Tree()}.Int(static_cast<int>(entt::to_integral(entity))).Str((std::string{"      "} + name).c_str());
    }

    bool IsShown(const ImGuiPath& row) { return Gui.Hover(row, Tree()); }

    void Create(const char* const kind) {
        Gui.Activate(ImGuiPath{ImGuiHarness::FindWindow("Hierarchy")}.Str("##Create"));
        Gui.ChooseMenuItem(kind);
    }

    void Search(const char* const text) {
        Gui.EnterText(ImGuiPath{ImGuiHarness::FindWindow("Hierarchy")}.Str("HierarchySearch").Str("##search"), text);
    }

    entt::entity Selected() { return EditorSelection::GetSelected(Registry); }

    HierarchyPanel Panel{};
    std::vector<entt::entity> Deleted{};
};

}

TEST_F(HierarchyPanelTest, AnEmptySceneCanBeDrawn) {
    Start();
    EXPECT_NE(Tree(), nullptr);
}

TEST_F(HierarchyPanelTest, ShowsNamedEntitiesMeshNodesAndLights) {
    const auto named{MakeNamed("Entity")};
    const auto meshNode{Registry.create()};
    Registry.emplace<MeshNode>(meshNode);
    const auto light{Registry.create()};
    Registry.emplace<PointLight>(light);
    Start();
    EXPECT_TRUE(IsShown(RootRow(named)));
    EXPECT_TRUE(IsShown(RootRow(meshNode)));
    EXPECT_TRUE(IsShown(RootRow(light)));
}

TEST_F(HierarchyPanelTest, HidesCamerasMeshEntitiesAndInternalEntities) {
    const auto camera{SceneTesting::MakeActiveEditorCamera(Registry)};
    Registry.emplace<Name>(camera, "Camera");
    const auto node{MakeNamed("Node")};
    const auto mesh{SceneTesting::AddMeshEntity(Registry, node)};
    const auto internalEntity{Registry.create()};
    Start();
    EXPECT_TRUE(IsShown(RootRow(node)));
    EXPECT_FALSE(IsShown(RootRow(camera)));
    EXPECT_FALSE(IsShown(RootRow(mesh)));
    EXPECT_FALSE(IsShown(RootRow(internalEntity)));
}

TEST_F(HierarchyPanelTest, ChildrenAreShownOnlyUnderTheirExpandedParent) {
    const auto parent{MakeNamed("Parent")};
    const auto child{MakeNamed("Child", parent)};
    Start();
    const auto childRow{RootRow(parent).Ptr(RowPtr(child))};
    EXPECT_FALSE(IsShown(RootRow(child))) << "a child is not a root";
    EXPECT_FALSE(IsShown(childRow)) << "collapsed by default";

    Gui.Activate(RootRow(parent));
    EXPECT_TRUE(IsShown(childRow));
}

TEST_F(HierarchyPanelTest, ClickingARowSelectsTheEntity) {
    const auto first{MakeNamed("First")};
    const auto second{MakeNamed("Second")};
    Start();

    ASSERT_TRUE(IsShown(RootRow(second)));
    Gui.Click();
    EXPECT_EQ(Selected(), second);

    ASSERT_TRUE(IsShown(RootRow(first)));
    Gui.Click();
    EXPECT_EQ(Selected(), first);
}

TEST_F(HierarchyPanelTest, ClickingEmptySpaceClearsTheSelection) {
    EditorSelection::Select(Registry, MakeNamed("Entity"));
    Start();
    Gui.MoveMouse(ImVec2{400.f, 370.f});
    Gui.Click();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(HierarchyPanelTest, SelectingAnEntityElsewhereRevealsIt) {
    const auto root{MakeNamed("Root")};
    const auto child{MakeNamed("Child", root)};
    const auto grandchild{MakeNamed("Grandchild", child)};
    Start();

    EditorSelection::Select(Registry, grandchild);
    Gui.Frame(3);

    EXPECT_TRUE(IsShown(RootRow(root).Ptr(RowPtr(child)).Ptr(RowPtr(grandchild))));
}

TEST_F(HierarchyPanelTest, ARevealedBranchCanStillBeCollapsed) {
    const auto root{MakeNamed("Root")};
    const auto child{MakeNamed("Child", root)};
    Start();
    EditorSelection::Select(Registry, child);
    Gui.Frame(3);
    ASSERT_TRUE(IsShown(RootRow(root).Ptr(RowPtr(child))));

    Gui.Activate(RootRow(root));
    EXPECT_FALSE(IsShown(RootRow(root).Ptr(RowPtr(child))));
}

TEST_F(HierarchyPanelTest, SearchShowsMatchingEntitiesAtAnyDepth) {
    const auto root{MakeNamed("House")};
    const auto child{MakeNamed("Red Door", root)};
    const auto other{MakeNamed("Tree")};
    Start();
    Search("DOOR");
    EXPECT_TRUE(IsShown(ResultRow(child, "Red Door")));
    EXPECT_FALSE(IsShown(ResultRow(root, "House")));
    EXPECT_FALSE(IsShown(ResultRow(other, "Tree")));
}

TEST_F(HierarchyPanelTest, SearchResultsCanBeSelected) {
    const auto root{MakeNamed("House")};
    const auto child{MakeNamed("Door", root)};
    Start();
    Search("door");
    Gui.Activate(ResultRow(child, "Door"));
    EXPECT_EQ(Selected(), child);
}

TEST_F(HierarchyPanelTest, SearchUsesTheDefaultNamesOfLights) {
    const auto light{Registry.create()};
    Registry.emplace<DirectionalLight>(light);
    Start();
    Search("directional");
    EXPECT_TRUE(IsShown(ResultRow(light, "Directional Light")));
}

TEST_F(HierarchyPanelTest, SearchWithoutResultsCanBeDrawn) {
    MakeNamed("House");
    Start();
    EXPECT_NO_FATAL_FAILURE(Search("nothing like this"));
}

TEST_F(HierarchyPanelTest, CreatesAnEmptyEntity) {
    Start();
    Create("Empty Entity");
    const auto entity{Selected()};
    ASSERT_TRUE(Registry.valid(entity)) << "the new entity is selected";
    EXPECT_EQ(Registry.get<Name>(entity).Value, "Empty Entity");
    EXPECT_TRUE((Registry.all_of<RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship>(entity)));
}

TEST_F(HierarchyPanelTest, CreatesAPointLight) {
    Start();
    Create("Point Light");
    const auto entity{Selected()};
    ASSERT_TRUE(Registry.valid(entity));
    EXPECT_TRUE((Registry.all_of<PointLight, BoundingBox, RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship>(entity)));
    EXPECT_GT(Registry.get<PointLight>(entity).Diffuse.r, 0.f) << "a new light must be visible";
}

TEST_F(HierarchyPanelTest, CreatesADirectionalLight) {
    Start();
    Create("Directional Light");
    const auto entity{Selected()};
    ASSERT_TRUE(Registry.valid(entity));
    EXPECT_TRUE((Registry.all_of<DirectionalLight, WorldTransform, ViewTransform, Projection>(entity)));
    EXPECT_GT(Registry.get<DirectionalLight>(entity).Diffuse.r, 0.f);
}

TEST_F(HierarchyPanelTest, TheCreationMenuOpensWithARightClickOnEmptySpace) {
    Start();
    Gui.MoveMouse(ImVec2{400.f, 370.f});
    Gui.Click(ImGuiMouseButton_Right);
    Gui.ChooseMenuItem("Empty Entity");
    EXPECT_TRUE(Registry.valid(Selected()));
}

TEST_F(HierarchyPanelTest, DeleteKeyDeletesTheSelectionWithItsChildren) {
    const auto parent{MakeNamed("Parent")};
    const auto child{MakeNamed("Child", parent)};
    const auto other{MakeNamed("Other")};
    Start();
    ASSERT_TRUE(IsShown(RootRow(parent)));
    Gui.Click();

    Gui.PressKey(ImGuiKey_Delete);

    EXPECT_FALSE(Registry.valid(parent));
    EXPECT_FALSE(Registry.valid(child));
    EXPECT_TRUE(Registry.valid(other));
    EXPECT_THAT(Deleted, testing::UnorderedElementsAre(parent, child));
}

TEST_F(HierarchyPanelTest, DeleteKeyWithoutSelectionDoesNothing) {
    const auto entity{MakeNamed("Entity")};
    Start();
    Gui.MoveMouse(ImVec2{400.f, 370.f});
    Gui.Click();
    Gui.PressKey(ImGuiKey_Delete);
    EXPECT_TRUE(Registry.valid(entity));
}

TEST_F(HierarchyPanelTest, DeleteKeyIsIgnoredWhileTypingInTheSearchField) {
    const auto entity{MakeNamed("Entity")};
    EditorSelection::Select(Registry, entity);
    Start();
    ImGui::ActivateItemByID(ImGuiPath{ImGuiHarness::FindWindow("Hierarchy")}.Str("HierarchySearch").Str("##search").Id());
    ImGui::GetCurrentContext()->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
    Gui.Frame(3);
    Gui.PressKey(ImGuiKey_Delete);
    EXPECT_TRUE(Registry.valid(entity));
}

TEST_F(HierarchyPanelTest, TheContextMenuDeletesTheEntityUnderTheCursor) {
    const auto target{MakeNamed("Target")};
    const auto selected{MakeNamed("Selected")};
    EditorSelection::Select(Registry, selected);
    Start();
    ASSERT_TRUE(IsShown(RootRow(target)));
    Gui.Click(ImGuiMouseButton_Right);
    Gui.ChooseMenuItem("Delete");
    EXPECT_FALSE(Registry.valid(target));
    EXPECT_TRUE(Registry.valid(selected));
}

TEST_F(HierarchyPanelTest, SurvivesEntitiesDestroyedElsewhere) {
    const auto parent{MakeNamed("Parent")};
    MakeNamed("Child", parent);
    Start();
    EditorSelection::Select(Registry, parent);
    Gui.Frame();
    Registry.destroy(parent);
    EXPECT_NO_FATAL_FAILURE(Gui.Frame(3));
}
