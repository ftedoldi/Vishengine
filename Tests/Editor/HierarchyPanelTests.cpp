#include "Camera/CameraFactory.h"
#include "Components/BoundingBox.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/MeshNode.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Editor/UI/EditorTheme.h"
#include "Support/GlmTesting.h"
#include "Support/ImGuiHarness.h"
#include "Support/PanelTest.h"
#include "Support/SceneTesting.h"

#include "Components/DeadTag.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/Name.h"
#include "Components/NotSavedTag.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Physics/Rope.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Editor/EditorSelection.h"
#include "Editor/Panels/HierarchyPanel.h"
#include "Systems/TransformSystem.h"

#include <gmock/gmock.h>

#include <string>
#include <vector>

namespace {

class HierarchyPanelTest : public PanelTest {
protected:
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

TEST_F(HierarchyPanelTest, ShowsTheCamerasOfTheScene) {
    const auto camera{Registry.create()};
    CameraFactory::AddCamera(Registry, camera);
    Start();
    EXPECT_TRUE(IsShown(RootRow(camera)));
}

TEST_F(HierarchyPanelTest, HidesTheCameraOfTheEditorMeshEntitiesAndInternalEntities) {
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

TEST_F(HierarchyPanelTest, CreatesASpotLightThatPointsDown) {
    Start();
    Create("Spot Light");
    const auto entity{Selected()};
    ASSERT_TRUE(Registry.valid(entity));
    EXPECT_TRUE((Registry.all_of<PointLight, LightCone, BoundingBox, RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship>(entity)));
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(entity).Value.Rotation * glm::vec3(0.f, 0.f, -1.f), glm::vec3(0.f, -1.f, 0.f), 1e-5f);
}

TEST_F(HierarchyPanelTest, CreatesADirectionalLight) {
    Start();
    Create("Directional Light");
    const auto entity{Selected()};
    ASSERT_TRUE(Registry.valid(entity));
    EXPECT_TRUE((Registry.all_of<DirectionalLight, RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship>(entity)));
    EXPECT_GT(Registry.get<DirectionalLight>(entity).Diffuse.r, 0.f);
}

TEST_F(HierarchyPanelTest, CreatesACameraWhereTheSceneIsSeenFrom) {
    const auto editorCamera{SceneTesting::MakeActiveEditorCamera(Registry, {0.f, 0.f, 10.f})};
    TransformSystem{}.Update(Registry);
    Start();
    Create("Camera");
    const auto camera{Selected()};
    ASSERT_TRUE(Registry.valid(camera));
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(camera).Value.Position, glm::vec3(0.f, 0.f, 10.f), 0.f);
    EXPECT_EQ(Registry.get<Camera>(camera).FovDegrees, Registry.get<Camera>(editorCamera).FovDegrees);
    EXPECT_FALSE((Registry.any_of<NotSavedTag, ActiveCameraTag>(camera))) << "it is of the scene";
}

TEST_F(HierarchyPanelTest, CreatesARopeInFrontOfTheCamera) {
    SceneTesting::MakeActiveEditorCamera(Registry, {0.f, 0.f, 10.f});
    // As in a frame: the panels are drawn after the transforms are updated.
    TransformSystem{}.Update(Registry);
    Start();
    Create("Rope");
    const auto entity{Selected()};
    ASSERT_TRUE(Registry.valid(entity));
    EXPECT_EQ(Registry.get<Name>(entity).Value, "Rope");
    EXPECT_TRUE((Registry.all_of<Rope, BoundingBox, RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship>(entity)));
    EXPECT_NEAR(Registry.get<RelativeTransform>(entity).Value.Position.z, 4.f, 1e-4f) << "6 m in front of the camera, which looks towards -Z";
}

TEST_F(HierarchyPanelTest, CreatesAClothInFrontOfTheCamera) {
    SceneTesting::MakeActiveEditorCamera(Registry, {0.f, 0.f, 10.f});
    TransformSystem{}.Update(Registry);
    Start();
    Create("Cloth");
    const auto entity{Selected()};
    ASSERT_TRUE(Registry.valid(entity));
    EXPECT_EQ(Registry.get<Name>(entity).Value, "Cloth");
    EXPECT_TRUE((Registry.all_of<Cloth, BoundingBox, RelativeTransform, WorldTransform, TransformDirtyFlag, Relationship>(entity)));
    EXPECT_NEAR(Registry.get<RelativeTransform>(entity).Value.Position.z, 3.f, 1e-4f) << "7 m in front of the camera, which looks towards -Z";
}

TEST_F(HierarchyPanelTest, CreatesLooseParticlesAndAFloor) {
    SceneTesting::MakeActiveEditorCamera(Registry, {0.f, 0.f, 10.f});
    TransformSystem{}.Update(Registry);
    Start();
    Create("Loose Particles");
    const auto particles{Selected()};
    ASSERT_TRUE(Registry.valid(particles));
    EXPECT_TRUE((Registry.all_of<LooseParticles, BoundingBox, RelativeTransform>(particles)));
    EXPECT_NEAR(Registry.get<RelativeTransform>(particles).Value.Position.z, 4.f, 1e-4f);

    Create("Physics Floor");
    const auto floor{Selected()};
    ASSERT_TRUE(Registry.valid(floor));
    EXPECT_EQ(Registry.get<Name>(floor).Value, "Physics Floor");
    EXPECT_TRUE((Registry.all_of<PlaneCollider, RelativeTransform>(floor)));
    EXPECT_NEAR(Registry.get<RelativeTransform>(floor).Value.Position.y, -1.5f, 1e-4f);
}

TEST_F(HierarchyPanelTest, TheCreationMenuOpensWithARightClickOnEmptySpace) {
    Start();
    Gui.MoveMouse(ImVec2{400.f, 370.f});
    Gui.Click(ImGuiMouseButton_Right);
    Gui.ChooseMenuItem("Empty Entity");
    EXPECT_TRUE(Registry.valid(Selected()));
}

TEST_F(HierarchyPanelTest, DeleteKeyMarksTheSelectionAsDead) {
    const auto parent{MakeNamed("Parent")};
    const auto child{MakeNamed("Child", parent)};
    const auto other{MakeNamed("Other")};
    Start();
    ASSERT_TRUE(IsShown(RootRow(parent)));
    Gui.Click();

    Gui.PressKey(ImGuiKey_Delete);

    EXPECT_TRUE(Registry.all_of<DeadTag>(parent));
    EXPECT_TRUE(Registry.valid(child)) << "nothing is destroyed while the panels are drawn";
    EXPECT_FALSE(Registry.all_of<DeadTag>(other));
}

TEST_F(HierarchyPanelTest, DeleteKeyWithoutSelectionDoesNothing) {
    const auto entity{MakeNamed("Entity")};
    Start();
    Gui.MoveMouse(ImVec2{400.f, 370.f});
    Gui.Click();
    Gui.PressKey(ImGuiKey_Delete);
    EXPECT_FALSE(Registry.all_of<DeadTag>(entity));
}

TEST_F(HierarchyPanelTest, DeleteKeyIsIgnoredWhileTypingInTheSearchField) {
    const auto entity{MakeNamed("Entity")};
    EditorSelection::Select(Registry, entity);
    Start();
    ImGui::ActivateItemByID(ImGuiPath{ImGuiHarness::FindWindow("Hierarchy")}.Str("HierarchySearch").Str("##search").Id());
    ImGui::GetCurrentContext()->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
    Gui.Frame(3);
    Gui.PressKey(ImGuiKey_Delete);
    EXPECT_FALSE(Registry.all_of<DeadTag>(entity));
}

TEST_F(HierarchyPanelTest, TheContextMenuDeletesTheEntityUnderTheCursor) {
    const auto target{MakeNamed("Target")};
    const auto selected{MakeNamed("Selected")};
    EditorSelection::Select(Registry, selected);
    Start();
    ASSERT_TRUE(IsShown(RootRow(target)));
    Gui.Click(ImGuiMouseButton_Right);
    Gui.ChooseMenuItem("Delete");
    EXPECT_TRUE(Registry.all_of<DeadTag>(target));
    EXPECT_FALSE(Registry.all_of<DeadTag>(selected));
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

// ---------------------------------------------------------------------------------------------------------------------
// Large scenes
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class LargeHierarchyTest : public HierarchyPanelTest {
protected:
    std::vector<entt::entity> MakeMany(const int count, const entt::entity parent = entt::null) {
        std::vector<entt::entity> entities{};
        for (int i{0}; i < count; ++i) {
            entities.push_back(MakeNamed(("Node " + std::to_string(i)).c_str(), parent));
        }
        return entities;
    }

    static int VertexCount() { return ImGui::GetDrawData()->TotalVtxCount; }

    void Select(const entt::entity entity) {
        EditorSelection::Select(Registry, entity);
        Gui.Frame(4);
    }
};

}

TEST_F(LargeHierarchyTest, OnlyTheRowsInViewAreDrawn) {
    MakeMany(100);
    Start();
    const int vertexCount{VertexCount()};
    MakeMany(20000);
    Gui.Frame(3);
    EXPECT_LT(VertexCount(), vertexCount * 11 / 10) << "the cost must not depend on the size of the scene";
}

TEST_F(LargeHierarchyTest, OnlyTheChildrenInViewAreDrawn) {
    const auto parent{MakeNamed("Parent")};
    MakeMany(100, parent);
    Start();
    Gui.Activate(RootRow(parent));
    const int vertexCount{VertexCount()};
    MakeMany(20000, parent);
    Gui.Frame(3);
    EXPECT_LT(VertexCount(), vertexCount * 11 / 10);
}

TEST_F(LargeHierarchyTest, OnlyTheSearchResultsInViewAreDrawn) {
    MakeMany(100);
    Start();
    Search("node");
    const int vertexCount{VertexCount()};
    MakeMany(20000);
    Gui.Frame(3);
    EXPECT_LT(VertexCount(), vertexCount * 11 / 10);
}

TEST_F(LargeHierarchyTest, SelectingElsewhereScrollsToTheRow) {
    const auto entities{MakeMany(5000)};
    Start();
    for (const std::size_t index : {4999, 0, 2500}) {
        Select(entities[index]);
        EXPECT_TRUE(IsShown(RootRow(entities[index]))) << index;
    }
}

TEST_F(LargeHierarchyTest, SelectingElsewhereScrollsToADeepRow) {
    MakeMany(1000);
    const auto parent{MakeNamed("Parent")};
    const auto children{MakeMany(3000, parent)};
    const auto grandchildren{MakeMany(3000, children[1500])};
    MakeMany(1000);
    Start();
    Select(grandchildren[2000]);
    // The ancestors are far above the view, but still define the row.
    EXPECT_TRUE(IsShown(RootRow(parent).Ptr(RowPtr(children[1500])).Ptr(RowPtr(grandchildren[2000]))));
    Select(children[2999]);
    EXPECT_TRUE(IsShown(RootRow(parent).Ptr(RowPtr(children[2999]))));
}

TEST_F(LargeHierarchyTest, RowsBelowTheViewCanBeClicked) {
    const auto entities{MakeMany(5000)};
    Start();
    Select(entities[3000]);
    ASSERT_TRUE(IsShown(RootRow(entities[3003])));
    Gui.Click();
    EXPECT_EQ(Selected(), entities[3003]);
}

TEST_F(LargeHierarchyTest, TheScrollRangeFollowsTheNumberOfRows) {
    MakeMany(1000);
    Start();
    const float range{Tree()->ScrollMax.y};
    EXPECT_GT(range, 1000.f * 15.f);
    MakeMany(1000);
    Gui.Frame(3);
    EXPECT_NEAR(Tree()->ScrollMax.y, range * 2.f, range * 0.1f);
}

TEST_F(LargeHierarchyTest, CollapsingWhileScrolledInsideABranchIsSafe) {
    const auto parent{MakeNamed("Parent")};
    const auto children{MakeMany(3000, parent)};
    const auto last{MakeNamed("Last")};
    Start();
    Select(children[2000]);
    Gui.Activate(RootRow(parent));
    EXPECT_TRUE(IsShown(RootRow(parent)));
    EXPECT_TRUE(IsShown(RootRow(last)));
    EXPECT_FALSE(IsShown(RootRow(parent).Ptr(RowPtr(children[2000]))));
}

// ---------------------------------------------------------------------------------------------------------------------
// The list of rows is cached: it must follow the scene
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(HierarchyPanelTest, EntitiesAddedAndDestroyedLaterAreFollowed) {
    const auto first{MakeNamed("First")};
    Start();
    const auto second{MakeNamed("Second")};
    Gui.Frame(2);
    EXPECT_TRUE(IsShown(RootRow(second)));
    Registry.destroy(first);
    Gui.Frame(2);
    EXPECT_FALSE(IsShown(RootRow(first)));
    EXPECT_TRUE(IsShown(RootRow(second)));
}

TEST_F(HierarchyPanelTest, ChildrenAddedToAnExpandedRowAreShown) {
    const auto parent{MakeNamed("Parent")};
    MakeNamed("First child", parent);
    Start();
    Gui.Activate(RootRow(parent));
    const auto child{MakeNamed("Second child", parent)};
    Gui.Frame(2);
    EXPECT_TRUE(IsShown(RootRow(parent).Ptr(RowPtr(child))));
}

TEST_F(HierarchyPanelTest, ReparentedEntitiesAreFollowed) {
    const auto parent{MakeNamed("Parent")};
    const auto entity{MakeNamed("Entity")};
    Start();
    ASSERT_TRUE(IsShown(RootRow(entity)));
    Registry.patch<Relationship>(entity, [parent](Relationship& relationship) { relationship.Parent = parent; });
    Registry.patch<Relationship>(parent, [entity](Relationship& relationship) { relationship.Children.push_back(entity); });
    Gui.Frame(2);
    EXPECT_FALSE(IsShown(RootRow(entity)));
}

TEST_F(HierarchyPanelTest, SearchResultsFollowTheScene) {
    const auto renamed{MakeNamed("Something")};
    Start();
    Search("door");
    const auto added{MakeNamed("Door")};
    Registry.patch<Name>(renamed, [](Name& name) { name.Value = "Back door"; });
    Gui.Frame(2);
    EXPECT_TRUE(IsShown(ResultRow(added, "Door")));
    EXPECT_TRUE(IsShown(ResultRow(renamed, "Back door")));
    Registry.destroy(added);
    Gui.Frame(2);
    EXPECT_FALSE(IsShown(ResultRow(added, "Door")));
}

TEST_F(HierarchyPanelTest, AnEntityThatIsNotOfTheSceneIsFollowed) {
    const auto entity{MakeNamed("Entity")};
    Start();
    Registry.emplace<NotSavedTag>(entity);
    Gui.Frame(2);
    EXPECT_FALSE(IsShown(RootRow(entity)));
    Registry.remove<NotSavedTag>(entity);
    Gui.Frame(2);
    EXPECT_TRUE(IsShown(RootRow(entity)));
}

TEST(HierarchyPanel, StopsListeningToTheRegistryWhenDestroyed) {
    ImGuiHarness gui{};
    EditorTheme::LoadFonts();
    entt::registry registry{};
    entt::dispatcher dispatcher{};
    {
        HierarchyPanel panel{};
        gui.SetUI([&] { panel.OnRender(dispatcher, registry); });
        gui.Frame(2);
        gui.SetUI({});
    }
    EXPECT_NO_FATAL_FAILURE(registry.emplace<Name>(registry.create(), "Entity"));
}
