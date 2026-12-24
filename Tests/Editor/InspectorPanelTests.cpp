#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "Components/BoundingBox.h"
#include "Components/Camera/Camera.h"
#include "Components/MeshNode.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Support/GlmTesting.h"
#include "Support/ImGuiHarness.h"
#include "Support/PanelTest.h"
#include "Support/SceneTesting.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/Mesh.h"
#include "Components/Name.h"
#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/CapsuleCollider.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Physics/Rope.h"
#include "Components/Physics/SphereCollider.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Core/Reflection/EngineReflection.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Reflection/Reflection.h"
#include "Core/Reflection/Registration.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Editor/EditorSelection.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Resources/ViewportSizes.h"
#include "Systems/CameraProjectionSystem.h"
#include "Systems/TransformSystem.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace {

// As in the editor, where Engine registers the components of the engine.
class InspectorPanelTest : public PanelTest {
protected:
    InspectorPanelTest() { VE::Reflection::RegisterEngineComponents(); }

    // Every test registers what it needs: none shares the descriptions with another.
    ~InspectorPanelTest() override { entt::meta_reset(); }

    void Inspect(const entt::entity entity) {
        EditorSelection::Select(Registry, entity);
        Registry.clear<TransformDirtyFlag>();
        Entity = entity;
        Show(Panel);
    }

    // The contents of the panel are in an ID scope named after the entity.
    [[nodiscard]] ImGuiPath Path() const {
        return ImGuiPath{ImGuiHarness::FindWindow("Inspector")}.Int(static_cast<int>(entt::to_integral(Entity)));
    }

    ImGuiPath Property(const char* const component, const char* const table, const char* const property) const {
        return Path().Str(component).Str(table).Str(property);
    }

    ImGuiPath TransformProperty(const char* const property) const { return Property("Transform", "TransformProperties", property); }

    // What is below the bottom of the panel is not shown, and ImGui opens no list and presses no button there.
    void ScrollToTheBottom() {
        auto* const inspector{ImGuiHarness::FindWindow("Inspector")};
        ImGui::SetScrollY(inspector, inspector->ScrollMax.y);
        Gui.Frame();
    }

    void AddComponent(const char* const component) {
        ScrollToTheBottom();
        Gui.Activate(Path().Str("Add Component"));
        Gui.ChooseMenuItem(component);
    }

    void RemoveComponent(const char* const component) {
        Gui.Activate(Path().Str(component).Str(component).Str("##options"));
        Gui.ChooseMenuItem("Remove component");
    }

    bool IsDirty() { return Registry.all_of<TransformDirtyFlag>(Entity); }

    Transform& RelativeTransformOf(const entt::entity entity) { return Registry.get<RelativeTransform>(entity).Value; }

    InspectorPanel Panel{};
    entt::entity Entity{entt::null};
};

}

TEST_F(InspectorPanelTest, CanBeDrawnWithoutASelection) {
    Show(Panel);
    EXPECT_NE(ImGuiHarness::FindWindow("Inspector"), nullptr);
}

TEST_F(InspectorPanelTest, SurvivesTheDeletionOfTheSelection) {
    Inspect(SceneTesting::MakeNode(Registry));
    Registry.destroy(Entity);
    EXPECT_NO_FATAL_FAILURE(Gui.Frame(2));
}

TEST_F(InspectorPanelTest, DrawingAloneChangesNothing) {
    const auto entity{SceneTesting::MakeNode(Registry, Transform{{1.f, 2.f, 3.f}, glm::angleAxis(1.f, glm::normalize(glm::vec3{1.f, 2.f, 3.f})), 2.f})};
    const auto before{RelativeTransformOf(entity)};
    Inspect(entity);
    EXPECT_TRANSFORM_NEAR(RelativeTransformOf(entity), before, 0.f);
    EXPECT_FALSE(IsDirty());
}

// ---------------------------------------------------------------------------------------------------------------------
// Name
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(InspectorPanelTest, RenamesTheEntity) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(entity, "Old name");
    Inspect(entity);
    Gui.EnterText(Path().Str("##Name"), "New name");
    EXPECT_EQ(Registry.get<Name>(entity).Value, "New name");
}

TEST_F(InspectorPanelTest, RenamingIsNotified) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(entity, "Old name");
    struct Listener {
        int Count{};
        void OnUpdate(entt::registry&, entt::entity) { ++Count; }
    } listener{};
    Registry.on_update<Name>().connect<&Listener::OnUpdate>(listener);
    Inspect(entity);
    EXPECT_EQ(listener.Count, 0);
    Gui.EnterText(Path().Str("##Name"), "New name");
    EXPECT_GT(listener.Count, 0) << "the hierarchy must update its search results";
    Registry.on_update<Name>().disconnect(&listener);
}

TEST_F(InspectorPanelTest, NamesAnEntityWithoutName) {
    Inspect(SceneTesting::MakeNode(Registry));
    EXPECT_FALSE(Registry.all_of<Name>(Entity)) << "looking at it does not change it";
    Gui.EnterText(Path().Str("##Name"), "Name");
    EXPECT_EQ(Registry.get<Name>(Entity).Value, "Name");
}

TEST_F(InspectorPanelTest, AcceptsNamesLongerThanTheField) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(entity, std::string(1000, 'x'));
    Inspect(entity);
    EXPECT_EQ(Registry.get<Name>(entity).Value.size(), 1000u) << "the name must not be truncated until it is edited";
}

// ---------------------------------------------------------------------------------------------------------------------
// Transform
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(InspectorPanelTest, EditsThePosition) {
    Inspect(SceneTesting::MakeNode(Registry, Transform{{1.f, 2.f, 3.f}}));
    Gui.EnterText(TransformProperty("Position").Str("Y").Str("##value"), "8");
    EXPECT_VEC3_NEAR(RelativeTransformOf(Entity).Position, glm::vec3(1.f, 8.f, 3.f), 1e-5f);
    EXPECT_TRUE(IsDirty());
}

TEST_F(InspectorPanelTest, ResetsOneAxisOfThePosition) {
    Inspect(SceneTesting::MakeNode(Registry, Transform{{1.f, 2.f, 3.f}}));
    Gui.Activate(TransformProperty("Position").Str("X").Str("X"));
    EXPECT_VEC3_NEAR(RelativeTransformOf(Entity).Position, glm::vec3(0.f, 2.f, 3.f), 0.f);
    EXPECT_TRUE(IsDirty());
}

TEST_F(InspectorPanelTest, EditsTheRotationInDegrees) {
    Inspect(SceneTesting::MakeNode(Registry));
    Gui.EnterText(TransformProperty("Rotation").Str("Y").Str("##value"), "90");
    EXPECT_ROTATION_NEAR(RelativeTransformOf(Entity).Rotation, glm::angleAxis(glm::radians(90.f), glm::vec3(0.f, 1.f, 0.f)), 1e-4f);
    EXPECT_TRUE(IsDirty());
}

TEST_F(InspectorPanelTest, RotationAxesAreEditedIndependently) {
    Inspect(SceneTesting::MakeNode(Registry));
    Gui.EnterText(TransformProperty("Rotation").Str("X").Str("##value"), "100");
    Gui.EnterText(TransformProperty("Rotation").Str("Y").Str("##value"), "200");
    Gui.EnterText(TransformProperty("Rotation").Str("Z").Str("##value"), "30");
    EXPECT_ROTATION_NEAR(RelativeTransformOf(Entity).Rotation, glm::quat(glm::radians(glm::vec3(100.f, 200.f, 30.f))), 1e-4f);
}

TEST_F(InspectorPanelTest, RotationsChangedElsewhereAreShown) {
    Inspect(SceneTesting::MakeNode(Registry));
    Gui.EnterText(TransformProperty("Rotation").Str("Z").Str("##value"), "45");
    // E.g. the gizmo.
    RelativeTransformOf(Entity).Rotation = glm::angleAxis(glm::radians(20.f), glm::vec3{1.f, 0.f, 0.f});
    Gui.Frame(2);
    Gui.EnterText(TransformProperty("Rotation").Str("Z").Str("##value"), "0");
    EXPECT_ROTATION_NEAR(RelativeTransformOf(Entity).Rotation, glm::angleAxis(glm::radians(20.f), glm::vec3(1.f, 0.f, 0.f)), 1e-4f);
}

TEST_F(InspectorPanelTest, EditsTheScaleOfEachAxis) {
    Inspect(SceneTesting::MakeNode(Registry));
    Gui.EnterText(TransformProperty("Scale").Str("X").Str("##value"), "2.5");
    Gui.EnterText(TransformProperty("Scale").Str("Z").Str("##value"), "0.5");
    EXPECT_VEC3_NEAR(RelativeTransformOf(Entity).Scale, glm::vec3(2.5f, 1.f, 0.5f), 1e-6f);
    EXPECT_TRUE(IsDirty());
}

TEST_F(InspectorPanelTest, TheScaleIsAlwaysPositive) {
    Inspect(SceneTesting::MakeNode(Registry));
    Gui.EnterText(TransformProperty("Scale").Str("Y").Str("##value"), "-3");
    EXPECT_GT(RelativeTransformOf(Entity).Scale.y, 0.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Mesh
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(InspectorPanelTest, ShowsMeshes) {
    const auto node{SceneTesting::MakeNode(Registry)};
    const auto mesh{SceneTesting::AddMeshEntity(Registry, node)};
    Registry.emplace<Mesh>(mesh, Handle<MeshAsset>{3, 1});
    SceneTesting::AddMeshEntity(Registry, node);// without Mesh component
    EXPECT_NO_FATAL_FAILURE(Inspect(node));
}

TEST_F(InspectorPanelTest, SurvivesMeshNodesWithoutMeshes) {
    const auto node{SceneTesting::MakeNode(Registry)};
    Registry.emplace<MeshNode>(node);
    EXPECT_NO_FATAL_FAILURE(Inspect(node));
}

// ---------------------------------------------------------------------------------------------------------------------
// Point light
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(InspectorPanelTest, EditsAPointLight) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<PointLight>(entity);
    Inspect(entity);
    Gui.EnterText(Property("Point Light", "Fields", "Linear").Str("##value"), "0.5");
    Gui.EnterText(Property("Point Light", "Fields", "Quadratic").Str("##value"), "100");
    EXPECT_FLOAT_EQ(Registry.get<PointLight>(entity).Linear, 0.5f);
    EXPECT_FLOAT_EQ(Registry.get<PointLight>(entity).Quadratic, 10.f) << "clamped";
}

TEST_F(InspectorPanelTest, EditsTheColorOfAPointLight) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<PointLight>(entity);
    Inspect(entity);
    // ImGui::ColorEdit3 names its red, green and blue fields as the coordinates of a vector.
    Gui.EnterText(Property("Point Light", "Fields", "Diffuse").Str("##value").Str("##Y"), "0.25");
    EXPECT_FLOAT_EQ(Registry.get<PointLight>(entity).Diffuse.g, 0.25f);
}

TEST_F(InspectorPanelTest, RemovesAPointLight) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<PointLight>(entity);
    Inspect(entity);
    RemoveComponent("Point Light");
    EXPECT_FALSE(Registry.all_of<PointLight>(entity));
    EXPECT_TRUE(Registry.valid(entity));
}

TEST_F(InspectorPanelTest, AddsAPointLight) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Point Light");
    EXPECT_TRUE((Registry.all_of<PointLight, BoundingBox, RelativeTransform, WorldTransform, Relationship, TransformDirtyFlag>(entity)));
}

TEST_F(InspectorPanelTest, AConeMakesAPointLightASpotLight) {
    Inspect(SceneTesting::MakeNode(Registry));
    AddComponent("Point Light");
    AddComponent("Light Cone");
    ASSERT_TRUE(Registry.all_of<LightCone>(Entity));
    // The light goes on being full up to the inner angle, which stays inside the outer one.
    Gui.EnterText(Property("Light Cone", "Fields", "Outer angle").Str("##value"), "10");
    EXPECT_GE(Registry.get<LightCone>(Entity).OuterAngle, Registry.get<LightCone>(Entity).InnerAngle);
}

TEST_F(InspectorPanelTest, AddingAPointLightKeepsTheExistingTransformAndBox) {
    const auto entity{SceneTesting::MakeBoxNode(Registry, {1.f, 2.f, 3.f}, 4.f)};
    Inspect(entity);
    AddComponent("Point Light");
    EXPECT_VEC3_NEAR(RelativeTransformOf(entity).Position, glm::vec3(1.f, 2.f, 3.f), 0.f);
    EXPECT_VEC3_NEAR(Registry.get<BoundingBox>(entity).Box.Max, glm::vec3{4.f}, 0.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Colliders
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(InspectorPanelTest, TheBoxFollowsASphereColliderThatIsEdited) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddSphereCollider(Registry, entity, {.Radius = 0.5f});
    Inspect(entity);
    EXPECT_FALSE(IsDirty()) << "drawing alone changes nothing";
    Gui.EnterText(Property("Sphere Collider", "Fields", "Radius").Str("##value"), "3");
    EXPECT_FLOAT_EQ(Registry.get<SphereCollider>(entity).Radius, 3.f);
    EXPECT_VEC3_NEAR(Registry.get<BoundingBox>(entity).Box.Max, glm::vec3{3.f}, 0.f);
    EXPECT_TRUE(IsDirty()) << "the octree takes the new box with the transform";
}

TEST_F(InspectorPanelTest, TheBoxFollowsASphereColliderThatIsRemoved) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddBoxCollider(Registry, entity, {.HalfSize = glm::vec3{0.5f}});
    PhysicsFactory::AddSphereCollider(Registry, entity, {.Radius = 3.f});
    Inspect(entity);
    RemoveComponent("Sphere Collider");
    EXPECT_FALSE(Registry.all_of<SphereCollider>(entity));
    EXPECT_VEC3_NEAR(Registry.get<BoundingBox>(entity).Box.Max, glm::vec3{0.5f}, 0.f) << "the box collider is left";
}

TEST_F(InspectorPanelTest, TheSidesOfABoxColliderAreNeverZero) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddBoxCollider(Registry, entity, {.HalfSize = {1.f, 1.f, 1.f}});
    Inspect(entity);
    Gui.EnterText(Property("Box Collider", "Fields", "Half size").Str("Y").Str("##value"), "0");
    EXPECT_VEC3_NEAR(Registry.get<BoxCollider>(entity).HalfSize, glm::vec3(1.f, 0.001f, 1.f), 0.f);
    EXPECT_VEC3_NEAR(Registry.get<BoundingBox>(entity).Box.Max, glm::vec3(1.f, 0.001f, 1.f), 0.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Directional light
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class DirectionalLightInspectorTest : public InspectorPanelTest {
protected:
    void SetUp() override {
        const auto light{Registry.create()};
        LightFactory::AddDirectionalLight(Registry, light);
        Inspect(light);
    }

    ImGuiPath ShadowProperty(const char* const property) const { return Property("Directional Light", "Shadows", property); }

    DirectionalLight& Light() { return Registry.get<DirectionalLight>(Entity); }

    // As the renderer sees it, in the next frame.
    glm::vec3 Direction() {
        TransformSystem{}.Update(Registry);
        return Registry.get<WorldTransform>(Entity).Value.Rotation * glm::vec3{0.f, 0.f, -1.f};
    }
};

}

TEST_F(DirectionalLightInspectorTest, EditsThePitch) {
    Gui.EnterText(TransformProperty("Pitch").Str("##value"), "-30");
    EXPECT_VEC3_NEAR(Direction(), glm::vec3(0.f, -0.5f, -std::cos(glm::radians(30.f))), 1e-4f);
}

TEST_F(DirectionalLightInspectorTest, EditsTheYaw) {
    Gui.EnterText(TransformProperty("Yaw").Str("##value"), "90");
    // It keeps the default pitch of -60 degrees.
    EXPECT_VEC3_NEAR(Direction(), glm::vec3(0.5f, -std::sin(glm::radians(60.f)), 0.f), 1e-4f);
}

TEST_F(DirectionalLightInspectorTest, EditingTheDirectionKeepsTheRotationNormalized) {
    for (const auto* const pitch : {"0", "45", "-89", "89"}) {
        Gui.EnterText(TransformProperty("Pitch").Str("##value"), pitch);
        EXPECT_NEAR(glm::length(Registry.get<RelativeTransform>(Entity).Value.Rotation), 1.f, 1e-3f) << "pitch " << pitch;
    }
}

TEST_F(DirectionalLightInspectorTest, TheLightCanPointStraightDown) {
    Gui.EnterText(TransformProperty("Pitch").Str("##value"), "-90");
    EXPECT_NEAR(glm::length(Registry.get<RelativeTransform>(Entity).Value.Rotation), 1.f, 1e-3f);
    EXPECT_NEAR(Direction().y, -1.f, 1e-3f);
}

TEST_F(DirectionalLightInspectorTest, TheYawSurvivesAVerticalDirection) {
    Gui.EnterText(TransformProperty("Yaw").Str("##value"), "90");
    Gui.EnterText(TransformProperty("Pitch").Str("##value"), "-90");
    Gui.EnterText(TransformProperty("Pitch").Str("##value"), "0");
    EXPECT_VEC3_NEAR(Direction(), glm::vec3(1.f, 0.f, 0.f), 2e-2f);
}

TEST_F(DirectionalLightInspectorTest, TheDirectionIsNotLostWhenTheTransformIsUpdated) {
    Gui.EnterText(TransformProperty("Pitch").Str("##value"), "-30");
    Registry.emplace_or_replace<TransformDirtyFlag>(Entity);
    EXPECT_VEC3_NEAR(Direction(), glm::vec3(0.f, -0.5f, -std::cos(glm::radians(30.f))), 1e-4f);
}

TEST_F(DirectionalLightInspectorTest, TheDirectionFollowsTheParent) {
    const auto parent{SceneTesting::MakeNode(Registry, Transform{glm::vec3{0.f}, CoordUtils::MakeRotation({0.f, 90.f})})};
    Registry.get<Relationship>(parent).Children.push_back(Entity);
    Registry.get<Relationship>(Entity).Parent = parent;
    Gui.EnterText(TransformProperty("Pitch").Str("##value"), "0");
    EXPECT_VEC3_NEAR(Direction(), glm::vec3(1.f, 0.f, 0.f), 1e-4f);
}

TEST_F(DirectionalLightInspectorTest, EditsTheColors) {
    Gui.EnterText(Property("Directional Light", "Fields", "Diffuse").Str("##value").Str("##Y"), "0.25");
    EXPECT_FLOAT_EQ(Light().Diffuse.g, 0.25f);
}

TEST_F(DirectionalLightInspectorTest, EditsTheShadowSettings) {
    Gui.EnterText(ShadowProperty("Range").Str("##value"), "42");
    EXPECT_FLOAT_EQ(Light().ShadowRange, 42.f);
}

TEST_F(DirectionalLightInspectorTest, CanBeRemoved) {
    RemoveComponent("Directional Light");
    EXPECT_FALSE(Registry.all_of<DirectionalLight>(Entity));
    EXPECT_TRUE(Registry.valid(Entity));
}

TEST_F(InspectorPanelTest, AddsADirectionalLight) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Directional Light");
    EXPECT_TRUE((Registry.all_of<DirectionalLight, RelativeTransform, WorldTransform, Relationship>(entity)));
}

// ---------------------------------------------------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(InspectorPanelTest, EditsACameraAndItsProjection) {
    const auto camera{SceneTesting::MakeActiveEditorCamera(Registry)};
    Inspect(camera);
    Gui.EnterText(Property("Camera", "Fields", "Field of view").Str("##value"), "60");
    EXPECT_FLOAT_EQ(Registry.get<Camera>(camera).FovDegrees, 60.f);
    constexpr Handle<Framebuffer> viewport{0, 1};
    RenderTargetFactory::CreateView(Registry, camera, viewport);
    Registry.ctx().emplace<ViewportSizes>().Sizes[viewport] = {100, 100};
    CameraProjectionSystem::Update(Registry);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, Registry.get<Camera>(camera).GetProjectionMatrix(1.f), 1e-6f);
}

TEST_F(InspectorPanelTest, ChoosesTheTypeOfACamera) {
    const auto entity{SceneTesting::MakeActiveEditorCamera(Registry)};
    Inspect(entity);
    Gui.Activate(Property("Camera", "Fields", "Type").Str("##value"));
    Gui.Activate(ImGuiPath{ImGuiHarness::TopPopup()}.Int(1).Str("Orthographic"));
    EXPECT_EQ(Registry.get<Camera>(entity).Type, CameraType::Orthographic);
}

TEST_F(InspectorPanelTest, AddsACameraWithWhatItNeeds) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Camera");
    EXPECT_TRUE((Registry.all_of<Camera, RelativeTransform, ViewTransform, Projection>(entity)));
}

TEST_F(InspectorPanelTest, CameraPlanesCannotCross) {
    const auto entity{SceneTesting::MakeActiveEditorCamera(Registry)};
    Inspect(entity);
    const auto& camera{Registry.get<Camera>(entity)};
    Gui.EnterText(Property("Camera", "Fields", "Near plane").Str("##value"), "9999");
    EXPECT_LT(camera.NearPlaneZDistance, camera.FarPlaneZDistance);
    Gui.EnterText(Property("Camera", "Fields", "Far plane").Str("##value"), "0");
    EXPECT_LT(camera.NearPlaneZDistance, camera.FarPlaneZDistance);
}

// ---------------------------------------------------------------------------------------------------------------------
// Add component
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(InspectorPanelTest, AddsATransform) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Transform");
    EXPECT_TRUE((Registry.all_of<RelativeTransform, WorldTransform, Relationship, TransformDirtyFlag>(entity)));
}

TEST_F(InspectorPanelTest, ALightCannotBeAddedTwice) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<PointLight>(entity).Constant = 5.f;
    Inspect(entity);
    AddComponent("Directional Light");
    AddComponent("Point Light");
    EXPECT_FALSE(Registry.all_of<DirectionalLight>(entity));
    EXPECT_FLOAT_EQ(Registry.get<PointLight>(entity).Constant, 5.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Components described with Reflection
// ---------------------------------------------------------------------------------------------------------------------

namespace {

enum class Shift : uint8_t {
    Day,
    Night,
};

// A struct inside a component.
struct Tool {
    VE_FIELD(.Min = 0.f, .Max = 10.f)
    float Weight{1.f};
    uint32_t Uses{0};
};

// Stands in for a component of the game, which the inspector knows only by its description.
struct Worker {
    float Fatigue{0.f};
    VE_FIELD(.Label = "Strength left", .Tooltip = "What the worker can still lift", .Min = 0.f, .Max = 100.f, .Format = "%.1f N")
    float Strength{80.f};
    bool IsResting{false};
    VE_FIELD(.Min = 1.f, .Max = 20.f)
    uint32_t Crew{1};
    glm::vec3 Home{};
    VE_FIELD(.Axes = "XZ")
    glm::vec2 Yard{};
    VE_FIELD(.Min = 1.f, .Max = 10.f)
    glm::uvec2 Teams{2, 3};
    VE_FIELD(.Min = -5.f, .Max = 5.f)
    int32_t Mood{0};
    std::string Nickname{"Bo"};
    glm::vec4 Shares{};
    VE_FIELD(.IsColor = true)
    glm::vec4 Vest{};
    glm::quat Heading{glm::quat::wxyz(1.f, 0.f, 0.f, 0.f)};
    entt::entity Foreman{entt::null};
    Tool Hammer{};
    Shift Turn{Shift::Day};
    // A type without a widget, which a scene cannot save either.
    std::vector<int> Unknown{};
};

struct UpdateListener {
    void OnUpdate(entt::registry&, const entt::entity entity) { Updated.push_back(entity); }

    std::vector<entt::entity> Updated{};
};

void Rest(Worker& worker) {
    worker.Fatigue = 0.f;
}

// Changes nothing: only replaces the worker.
void CallTheRoll(Worker&) {}

float StrengthOfTheCrew(const Worker& worker) {
    return worker.Strength * static_cast<float>(worker.Crew);
}

class ReflectedComponentTest : public InspectorPanelTest {
protected:
    ReflectedComponentTest() {
        VE::Reflection::RegisterFields<Tool>();
        VE::Reflection::RegisterComponent<Worker>()
            .data<nullptr, &StrengthOfTheCrew>("Strength of the crew")
            .func<&Rest>("Rest")
            .custom<VE::Reflection::ActionInfo>(VE::Reflection::ActionInfo{.Label = "Rest", .Tooltip = "Takes the fatigue away"})
            .func<&CallTheRoll>("CallTheRoll")
            .custom<VE::Reflection::ActionInfo>(VE::Reflection::ActionInfo{.Label = "Call the roll"});
        Registry.on_update<Worker>().connect<&UpdateListener::OnUpdate>(Listener);
        WorkerEntity = SceneTesting::MakeNode(Registry);
        Registry.emplace<Worker>(WorkerEntity);
    }

    ~ReflectedComponentTest() override {
        entt::meta_reset<Worker>();
        entt::meta_reset<Tool>();
        entt::meta_reset<Shift>();
    }

    [[nodiscard]] ImGuiPath Field(const char* const field) const { return Property("Worker", "Fields", field); }

    [[nodiscard]] const Worker& TheWorker() const { return Registry.get<const Worker>(WorkerEntity); }

    UpdateListener Listener{};
    entt::entity WorkerEntity{entt::null};
};

}

TEST_F(ReflectedComponentTest, EditsAFieldOfAComponentItKnowsOnlyByItsDescription) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Fatigue").Str("##value"), "0.75");
    EXPECT_FLOAT_EQ(TheWorker().Fatigue, 0.75f);
}

TEST_F(ReflectedComponentTest, AChangeIsHeardByWhoListens) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Fatigue").Str("##value"), "0.75");
    EXPECT_EQ(Listener.Updated, std::vector{WorkerEntity});
}

TEST_F(ReflectedComponentTest, DrawingAloneReplacesNothing) {
    Inspect(WorkerEntity);
    Gui.Frame(3);
    EXPECT_TRUE(Listener.Updated.empty());
}

TEST_F(ReflectedComponentTest, EditsEveryKindOfFieldItHasAWidgetFor) {
    Inspect(WorkerEntity);
    Gui.Activate(Field("Is resting").Str("##value"));
    Gui.EnterText(Field("Crew").Str("##value"), "12");
    Gui.EnterText(Field("Home").Str("Y").Str("##value"), "8");
    EXPECT_TRUE(TheWorker().IsResting);
    EXPECT_EQ(TheWorker().Crew, 12u);
    EXPECT_VEC3_NEAR(TheWorker().Home, glm::vec3(0.f, 8.f, 0.f), 0.f);
}

TEST_F(ReflectedComponentTest, AComputedNumberOfAnyKindIsShownAndCannotBeChanged) {
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    EXPECT_TRUE(Gui.Hover(Field("Strength of the crew").Str("##value"), ImGuiHarness::FindWindow("Inspector"))) << "it has the widget of its type";
    EXPECT_TRUE(ImGui::GetCurrentContext()->HoveredIdIsDisabled);
}

TEST_F(ReflectedComponentTest, EditsNumbersThatMayBeNegative) {
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.EnterText(Field("Mood").Str("##value"), "-3");
    EXPECT_EQ(TheWorker().Mood, -3);
    Gui.EnterText(Field("Mood").Str("##value"), "-30");
    EXPECT_EQ(TheWorker().Mood, -5) << "inside the limits of its info";
}

TEST_F(ReflectedComponentTest, EditsATextAndFourNumbersAndAColor) {
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.EnterText(Field("Nickname").Str("##value"), "Bruno");
    // ImGui gives each number of the four the scope of its index.
    Gui.EnterText(Field("Shares").Str("##value").Int(3).Str(""), "0.5");
    Gui.EnterText(Field("Vest").Str("##value").Str("##W"), "0.25");
    EXPECT_EQ(TheWorker().Nickname, "Bruno");
    EXPECT_FLOAT_EQ(TheWorker().Shares.w, 0.5f);
    EXPECT_FLOAT_EQ(TheWorker().Vest.a, 0.25f);
}

TEST_F(ReflectedComponentTest, EditsARotationInDegrees) {
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.EnterText(Field("Heading").Str("Y").Str("##value"), "90");
    EXPECT_ROTATION_NEAR(TheWorker().Heading, glm::angleAxis(glm::radians(90.f), glm::vec3(0.f, 1.f, 0.f)), 1.e-5f);
}

TEST_F(ReflectedComponentTest, EditsTheFieldsOfAStruct) {
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.EnterText(Field("Hammer").Str("Weight").Str("##value"), "50");
    Gui.EnterText(Field("Hammer").Str("Uses").Str("##value"), "7");
    EXPECT_FLOAT_EQ(TheWorker().Hammer.Weight, 10.f) << "inside the limits of its info";
    EXPECT_EQ(TheWorker().Hammer.Uses, 7u);
}

TEST_F(ReflectedComponentTest, TakesAwayAReferenceToAnEntity) {
    const auto foreman{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(foreman, "Ada");
    Registry.get<Worker>(WorkerEntity).Foreman = foreman;
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.Activate(Field("Foreman").Str("x##clear"));
    EXPECT_TRUE(TheWorker().Foreman == entt::null);
    EXPECT_EQ(Listener.Updated, std::vector{WorkerEntity});
}

TEST_F(ReflectedComponentTest, SurvivesAReferenceToAnEntityThatIsGone) {
    const auto foreman{Registry.create()};
    Registry.get<Worker>(WorkerEntity).Foreman = foreman;
    Registry.destroy(foreman);
    EXPECT_NO_FATAL_FAILURE(Inspect(WorkerEntity));
    EXPECT_TRUE(Listener.Updated.empty());
}

TEST_F(ReflectedComponentTest, ShowsAFieldWithTheLabelOfItsInfo) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Strength left").Str("##value"), "50");
    EXPECT_FLOAT_EQ(TheWorker().Strength, 50.f);
}

TEST_F(ReflectedComponentTest, KeepsAFloatInsideTheLimitsOfItsInfo) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Strength left").Str("##value"), "500");
    EXPECT_FLOAT_EQ(TheWorker().Strength, 100.f);
}

TEST_F(ReflectedComponentTest, KeepsACountInsideTheLimitsOfItsInfo) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Crew").Str("##value"), "0");
    EXPECT_EQ(TheWorker().Crew, 1u);
}

TEST_F(ReflectedComponentTest, AFieldWithoutInfoHasNoLimits) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Fatigue").Str("##value"), "-3");
    EXPECT_FLOAT_EQ(TheWorker().Fatigue, -3.f);
}

TEST_F(ReflectedComponentTest, ChoosesAValueOfAnEnumByItsName) {
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.Activate(Field("Turn").Str("##value"));
    // ImGui gives each value of the list the scope of its index.
    Gui.Activate(ImGuiPath{ImGuiHarness::TopPopup()}.Int(1).Str("Night"));
    EXPECT_EQ(TheWorker().Turn, Shift::Night);
    EXPECT_EQ(Listener.Updated, std::vector{WorkerEntity});
}

TEST_F(ReflectedComponentTest, EditsAVectorOfTwoAlongTheAxesOfItsInfo) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Yard").Str("Z").Str("##value"), "4");
    EXPECT_EQ(TheWorker().Yard, glm::vec2(0.f, 4.f));
}

TEST_F(ReflectedComponentTest, KeepsAVectorOfTwoCountsInsideTheLimitsOfItsInfo) {
    Inspect(WorkerEntity);
    Gui.EnterText(Field("Teams").Str("Y").Str("##value"), "0");
    EXPECT_EQ(TheWorker().Teams, glm::uvec2(2, 1));
}

namespace {

// A component with a label of its own and its fields in groups.
struct VE_COMPONENT(.Label = "Tower crane", .Category = VE::Reflection::ComponentCategory::Physics) Crane {
    float Height{20.f};
    VE_FIELD(.Group = "Arm")
    float Reach{15.f};
    VE_FIELD(.Group = "Arm")
    float Load{2.f};
};

// A component that the editor would show in its own way.
struct VE_COMPONENT(.IsHiddenInInspector = true) Scaffold {
    float Height{10.f};
};

class InfoOfAComponentTest : public InspectorPanelTest {
protected:
    InfoOfAComponentTest() {
        VE::Reflection::RegisterComponent<Crane>();
        CraneEntity = SceneTesting::MakeNode(Registry);
        Registry.emplace<Crane>(CraneEntity);
    }

    ~InfoOfAComponentTest() override { entt::meta_reset<Crane>(); }

    entt::entity CraneEntity{entt::null};
};

}

TEST_F(InfoOfAComponentTest, ShowsAComponentWithTheLabelOfItsInfo) {
    Inspect(CraneEntity);
    Gui.EnterText(Property("Tower crane", "Fields", "Height").Str("##value"), "30");
    EXPECT_FLOAT_EQ(Registry.get<Crane>(CraneEntity).Height, 30.f);
}

TEST_F(InfoOfAComponentTest, ShowsTheFieldsOfAGroupInATableOfTheirOwn) {
    Inspect(CraneEntity);
    Gui.EnterText(Property("Tower crane", "Arm", "Reach").Str("##value"), "25");
    Gui.EnterText(Property("Tower crane", "Arm", "Load").Str("##value"), "4");
    EXPECT_FLOAT_EQ(Registry.get<Crane>(CraneEntity).Reach, 25.f);
    EXPECT_FLOAT_EQ(Registry.get<Crane>(CraneEntity).Load, 4.f);
}

TEST_F(InfoOfAComponentTest, RemovesAComponentItKnowsOnlyByItsDescription) {
    Inspect(CraneEntity);
    RemoveComponent("Tower crane");
    EXPECT_FALSE(Registry.all_of<Crane>(CraneEntity));
}

TEST_F(InspectorPanelTest, NeitherShowsNorOffersAComponentHiddenInTheInspector) {
    VE::Reflection::RegisterComponent<Scaffold>();
    const auto withScaffold{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Scaffold>(withScaffold);
    Inspect(withScaffold);
    EXPECT_FALSE(Gui.Hover(Path().Str("Scaffold"), ImGuiHarness::FindWindow("Inspector")));

    const auto withoutScaffold{SceneTesting::MakeNode(Registry)};
    Inspect(withoutScaffold);
    AddComponent("Scaffold");
    EXPECT_FALSE(Registry.all_of<Scaffold>(withoutScaffold));
}

TEST_F(InspectorPanelTest, ShowsTheNameAndTheTransformOnlyInTheirOwnWay) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    // The section of a reflected component would be named after its type.
    EXPECT_FALSE(Gui.Hover(Path().Str("Name"), ImGuiHarness::FindWindow("Inspector")));
    EXPECT_TRUE(Gui.Hover(Path().Str("##Name"), ImGuiHarness::FindWindow("Inspector")));
    EXPECT_FALSE(Gui.Hover(Path().Str("RelativeTransform"), ImGuiHarness::FindWindow("Inspector")));
    EXPECT_TRUE(Gui.Hover(Path().Str("Transform"), ImGuiHarness::FindWindow("Inspector")));
}

namespace {

// A crane stays where it is built: no Remove.
struct BuiltCraneOperations {
    static void Add(entt::registry& registry, const entt::entity entity) {
        registry.emplace<Crane>(entity);
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return !registry.all_of<Crane>(entity);
    }

    static void Replace(entt::registry& registry, const entt::entity entity, const Crane& crane) {
        registry.replace<Crane>(entity, crane);
    }
};

}

TEST_F(InspectorPanelTest, DoesNotOfferToRemoveAComponentWhoseOperationsCannot) {
    VE::Reflection::RegisterComponent<Crane, BuiltCraneOperations>();
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Crane>(entity);
    Inspect(entity);
    EXPECT_TRUE(Gui.Hover(Path().Str("Tower crane"), ImGuiHarness::FindWindow("Inspector")));
    EXPECT_FALSE(Gui.Hover(Path().Str("Tower crane").Str("Tower crane").Str("##options"), ImGuiHarness::FindWindow("Inspector")));
}

TEST_F(InfoOfAComponentTest, AddsAComponentItKnowsOnlyByItsDescription) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Inspect(entity);
    AddComponent("Tower crane");
    ASSERT_TRUE(Registry.all_of<Crane>(entity));
    EXPECT_FLOAT_EQ(Registry.get<Crane>(entity).Height, 20.f);
}

TEST_F(ReflectedComponentTest, RemovesOnlyTheComponentItWasAskedTo) {
    Registry.emplace<Crane>(WorkerEntity);
    VE::Reflection::RegisterComponent<Crane>();
    Inspect(WorkerEntity);
    RemoveComponent("Worker");
    EXPECT_FALSE(Registry.all_of<Worker>(WorkerEntity));
    EXPECT_TRUE(Registry.all_of<Crane>(WorkerEntity));
    entt::meta_reset<Crane>();
}

TEST_F(ReflectedComponentTest, DoesAnActionOnTheComponent) {
    Registry.patch<Worker>(WorkerEntity, [](Worker& worker) { worker.Fatigue = 0.8f; });
    Listener.Updated.clear();
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.Activate(Path().Str("Worker").Str("Rest"));
    EXPECT_FLOAT_EQ(TheWorker().Fatigue, 0.f);
    EXPECT_EQ(Listener.Updated, std::vector{WorkerEntity});
}

TEST_F(ReflectedComponentTest, ReplacesTheComponentAfterAnActionThatChangesNothing) {
    Inspect(WorkerEntity);
    ScrollToTheBottom();
    Gui.Activate(Path().Str("Worker").Str("Call the roll"));
    EXPECT_EQ(Listener.Updated, std::vector{WorkerEntity});
}

// ---------------------------------------------------------------------------------------------------------------------
// Cloth, which the engine registers
// ---------------------------------------------------------------------------------------------------------------------

namespace {

struct ClothListener {
    void OnUpdate(entt::registry&, const entt::entity entity) { Updated.push_back(entity); }

    std::vector<entt::entity> Updated{};
};

class EngineComponentsTest : public InspectorPanelTest {};

class ClothInspectorTest : public EngineComponentsTest {
protected:
    ClothInspectorTest() {
        ClothEntity = SceneTesting::MakeNode(Registry);
        PhysicsFactory::AddCloth(Registry, ClothEntity);
        Registry.on_update<Cloth>().connect<&ClothListener::OnUpdate>(Listener);
    }

    [[nodiscard]] const Cloth& TheCloth() const { return Registry.get<const Cloth>(ClothEntity); }

    ClothListener Listener{};
    entt::entity ClothEntity{entt::null};
};

}

TEST_F(ClothInspectorTest, EditsTheMassInKilograms) {
    Inspect(ClothEntity);
    Gui.EnterText(Property("Cloth", "Fields", "Mass").Str("##value"), "2");
    EXPECT_FLOAT_EQ(TheCloth().Mass, 2.f);
}

TEST_F(ClothInspectorTest, KeepsTheMassAboveZero) {
    Inspect(ClothEntity);
    Gui.EnterText(Property("Cloth", "Fields", "Mass").Str("##value"), "0");
    EXPECT_FLOAT_EQ(TheCloth().Mass, 0.001f);
}

TEST_F(ClothInspectorTest, EditsTheSizeAlongZ) {
    Inspect(ClothEntity);
    Gui.EnterText(Property("Cloth", "Fields", "Size").Str("Z").Str("##value"), "3");
    EXPECT_FLOAT_EQ(TheCloth().Size.y, 3.f);
}

TEST_F(ClothInspectorTest, EditsTheComplianceInItsGroup) {
    Inspect(ClothEntity);
    ScrollToTheBottom();
    Gui.EnterText(Property("Cloth", "Compliance", "Bend").Str("##value"), "5");
    EXPECT_FLOAT_EQ(TheCloth().BendCompliance, 5.f);
}

TEST_F(ClothInspectorTest, MakesTheClothAgainByReplacingIt) {
    Inspect(ClothEntity);
    ScrollToTheBottom();
    Gui.Activate(Path().Str("Cloth").Str("Make again"));
    EXPECT_EQ(Listener.Updated, std::vector{ClothEntity});
}

TEST_F(ClothInspectorTest, RemovesTheCloth) {
    Inspect(ClothEntity);
    RemoveComponent("Cloth");
    EXPECT_FALSE(Registry.all_of<Cloth>(ClothEntity));
}

TEST_F(ClothInspectorTest, AddsAClothWithWhatItNeeds) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Cloth");
    EXPECT_TRUE((Registry.all_of<Cloth, BoundingBox, RelativeTransform, WorldTransform, Relationship>(entity)));
}

TEST_F(ClothInspectorTest, DoesNotAddAClothToARope) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddRope(Registry, entity);
    Inspect(entity);
    AddComponent("Cloth");
    EXPECT_FALSE(Registry.all_of<Cloth>(entity));
}

TEST_F(ClothInspectorTest, DoesNotAddARopeToACloth) {
    Inspect(ClothEntity);
    AddComponent("Rope");
    EXPECT_FALSE(Registry.all_of<Rope>(ClothEntity));
}

// ---------------------------------------------------------------------------------------------------------------------
// Rope and loose particles, which the engine registers
// ---------------------------------------------------------------------------------------------------------------------

namespace {

struct RopeListener {
    void OnUpdate(entt::registry&, const entt::entity entity) { Updated.push_back(entity); }

    std::vector<entt::entity> Updated{};
};

}

TEST_F(EngineComponentsTest, EditsTheLengthOfARopeInMeters) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddRope(Registry, entity);
    Inspect(entity);
    Gui.EnterText(Property("Rope", "Fields", "Length").Str("##value"), "5");
    EXPECT_FLOAT_EQ(Registry.get<Rope>(entity).Length, 5.f);
}

TEST_F(EngineComponentsTest, MakesTheRopeAgainByReplacingIt) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddRope(Registry, entity);
    RopeListener listener{};
    Registry.on_update<Rope>().connect<&RopeListener::OnUpdate>(listener);
    Inspect(entity);
    ScrollToTheBottom();
    Gui.Activate(Path().Str("Rope").Str("Make again"));
    EXPECT_EQ(listener.Updated, std::vector{entity});
}

TEST_F(EngineComponentsTest, AddsARopeWithWhatItNeeds) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Rope");
    EXPECT_TRUE((Registry.all_of<Rope, BoundingBox, RelativeTransform, WorldTransform, Relationship>(entity)));
}

TEST_F(EngineComponentsTest, EditsHowManyLooseParticlesAreAlongY) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddLooseParticles(Registry, entity);
    Inspect(entity);
    Gui.EnterText(Property("Loose Particles", "Fields", "Particles along").Str("Y").Str("##value"), "9");
    EXPECT_EQ(Registry.get<LooseParticles>(entity).Counts, glm::uvec3(6, 9, 6));
}

TEST_F(EngineComponentsTest, KeepsTheLooseParticlesInsideTheirLimits) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddLooseParticles(Registry, entity);
    Inspect(entity);
    Gui.EnterText(Property("Loose Particles", "Fields", "Particles along").Str("X").Str("##value"), "500");
    EXPECT_EQ(Registry.get<LooseParticles>(entity).Counts.x, 200u);
}

TEST_F(EngineComponentsTest, TheTotalOfTheLooseParticlesCanOnlyBeRead) {
    const entt::meta_data total{entt::resolve<LooseParticles>().data(entt::hashed_string::value("Total"))};
    ASSERT_TRUE(total);
    EXPECT_TRUE(total.is_const());
    entt::meta_any particles{LooseParticles{.Counts{2, 3, 4}}};
    EXPECT_EQ(total.get(particles).cast<uint32_t>(), 24u);
    EXPECT_FALSE(total.set(particles, 5u));
}

TEST_F(EngineComponentsTest, AddsASphereColliderWithABoxAsLargeAsItIs) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Sphere Collider");
    ASSERT_TRUE((Registry.all_of<SphereCollider, BoundingBox, RelativeTransform>(entity)));
    EXPECT_VEC3_NEAR(Registry.get<BoundingBox>(entity).Box.Max, glm::vec3{0.5f}, 0.f);
}

TEST_F(EngineComponentsTest, KeepsTheRadiusOfASphereColliderAboveAMillimeter) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddSphereCollider(Registry, entity);
    Inspect(entity);
    Gui.EnterText(Property("Sphere Collider", "Fields", "Radius").Str("##value"), "0");
    EXPECT_FLOAT_EQ(Registry.get<SphereCollider>(entity).Radius, 0.001f);
}

TEST_F(EngineComponentsTest, EditsTheHalfHeightOfACapsuleCollider) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddCapsuleCollider(Registry, entity);
    Inspect(entity);
    Gui.EnterText(Property("Capsule Collider", "Fields", "Half height").Str("##value"), "2");
    EXPECT_FLOAT_EQ(Registry.get<CapsuleCollider>(entity).HalfHeight, 2.f);
}

TEST_F(EngineComponentsTest, RemovesAPlaneCollider) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddPlaneCollider(Registry, entity);
    Inspect(entity);
    RemoveComponent("Plane Collider");
    EXPECT_FALSE(Registry.all_of<PlaneCollider>(entity));
}

TEST_F(EngineComponentsTest, AddsAMeshColliderToAMeshNode) {
    const auto node{SceneTesting::MakeNode(Registry)};
    static_cast<void>(SceneTesting::AddMeshEntity(Registry, node));
    Inspect(node);
    AddComponent("Mesh Collider");
    EXPECT_TRUE(Registry.all_of<MeshCollider>(node));
}

TEST_F(EngineComponentsTest, DoesNotAddAMeshColliderToAnEntityWithoutMeshes) {
    const auto node{SceneTesting::MakeNode(Registry)};
    Inspect(node);
    AddComponent("Mesh Collider");
    EXPECT_FALSE(Registry.all_of<MeshCollider>(node));
}

TEST_F(EngineComponentsTest, AddsLooseParticlesWithWhatTheyNeed) {
    const auto entity{Registry.create()};
    Registry.emplace<Name>(entity, "Entity");
    Inspect(entity);
    AddComponent("Loose Particles");
    EXPECT_TRUE((Registry.all_of<LooseParticles, BoundingBox, RelativeTransform, WorldTransform, Relationship>(entity)));
}

TEST_F(EngineComponentsTest, MakesAnEffectOfWhatIsMadeOfParticles) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddRope(Registry, entity);
    Inspect(entity);
    AddComponent("Physics Effect");
    ASSERT_TRUE(Registry.all_of<PhysicsEffectTag>(entity));
    RemoveComponent("Physics Effect");
    EXPECT_FALSE(Registry.all_of<PhysicsEffectTag>(entity));
}

TEST_F(EngineComponentsTest, DoesNotMakeAnEffectOfWhatHasNoParticles) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    PhysicsFactory::AddSphereCollider(Registry, entity);
    Inspect(entity);
    AddComponent("Physics Effect");
    EXPECT_FALSE(Registry.all_of<PhysicsEffectTag>(entity));
}
