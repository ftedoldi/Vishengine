#include "Support/GlmTesting.h"
#include "Support/ImGuiHarness.h"
#include "Support/SceneTesting.h"

#include "Components/PickingComponents.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Editor/EditorSelection.h"
#include "Editor/ScenePanelInputState.h"
#include "Systems/CameraSystem.h"
#include "Systems/PickingSystem.h"
#include "Systems/SpatialSystem.h"
#include "Systems/TransformSystem.h"

#include <GLFW/glfw3.h>
#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <optional>
#include <string>

using SceneTesting::MakeBoxNode;

namespace {

// The viewport is 400 x 400 at (100, 50); the camera is at the origin, looks down -Z and has a 90 degrees FOV.
class PickingSystemTest : public testing::Test {
protected:
    void SetUp() override {
        Registry.ctx().emplace<ScenePanelInputState>().IsHovered = true;
        Dispatcher.trigger<ScenePanelEvents::ScenePanelMouseMovedEvent>({glm::vec2{100.f, 50.f}});
        Dispatcher.trigger<ScenePanelEvents::ScenePanelResizedEvent>({glm::vec2{400.f, 400.f}});
    }

    void Start() {
        CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
        Transforms.Init(Registry);
        Spatial.Init();
    }

    void Click(const float x, const float y, const int button = GLFW_MOUSE_BUTTON_LEFT, const int action = GLFW_PRESS) {
        Dispatcher.trigger<WindowsEvents::MousePressedEvent>({button, action, x, y});
    }

    // Answers the pick requests, in place of the renderer.
    void Answer(const std::optional<RaycastHit>& meshHit = {}) {
        for (const auto request : Registry.view<PickRequest>()) {
            Registry.emplace_or_replace<PickResult>(request, meshHit);
        }
    }

    // A click, and the frame after it.
    void ClickAndUpdate(const float x, const float y, const std::optional<RaycastHit>& meshHit = {}) {
        Click(x, y);
        Answer(meshHit);
        Picking.Update();
    }

    void ClickCenter(const std::optional<RaycastHit>& meshHit = {}) { ClickAndUpdate(300.f, 250.f, meshHit); }

    entt::entity Selected() const { return EditorSelection::GetSelected(Registry); }

    // ImGuizmo is asked whether the gizmo is being used.
    ImGuiHarness ImGuiContext{};

    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
    Octree Tree{};
    TransformSystem Transforms{};
    SpatialSystem Spatial{&Tree, Registry, Dispatcher};
    PickingSystem Picking{&Tree, Dispatcher, Registry};
    entt::entity CameraEntity{};
};

}

TEST_F(PickingSystemTest, ClickingAnEntitySelectsIt) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Start();
    ClickCenter();
    EXPECT_EQ(Selected(), entity);
}

TEST_F(PickingSystemTest, TheClosestEntityIsSelected) {
    MakeBoxNode(Registry, {0.f, 0.f, -20.f}, 5.f);
    const auto front{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Start();
    ClickCenter();
    EXPECT_EQ(Selected(), front);
}

TEST_F(PickingSystemTest, ClickingEmptySpaceClearsTheSelection) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Start();
    EditorSelection::Select(Registry, entity);
    ClickAndUpdate(110.f, 60.f);
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, EntitiesBehindTheCameraCannotBePicked) {
    MakeBoxNode(Registry, {0.f, 0.f, 10.f});
    Start();
    ClickCenter();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, EntitiesBeyondTheFarPlaneCannotBePicked) {
    MakeBoxNode(Registry, {0.f, 0.f, -150.f});
    MakeBoxNode(Registry, {50.f, 0.f, 0.f});
    Start();
    ClickCenter();
    EXPECT_TRUE(Selected() == entt::null);
}

struct PickTarget {
    const char* Name{};
    float X{};
    float Y{};
    glm::vec3 Position{};
};

// At distance 10 the view spans [-10, 10] on both axes: 1 unit is 20 pixels.
class PickingPositions : public PickingSystemTest, public testing::WithParamInterface<PickTarget> {};

TEST_P(PickingPositions, TheClickIsMappedToTheRightRay) {
    const auto target{MakeBoxNode(Registry, GetParam().Position, 0.4f)};
    MakeBoxNode(Registry, {0.f, 0.f, -10.f}, 0.4f);
    Start();
    ClickAndUpdate(GetParam().X, GetParam().Y);
    EXPECT_EQ(Selected(), target);
}

INSTANTIATE_TEST_SUITE_P(Viewport, PickingPositions,
                         testing::Values(PickTarget{"Left", 200.f, 250.f, {-5.f, 0.f, -10.f}},
                                         PickTarget{"Right", 400.f, 250.f, {5.f, 0.f, -10.f}},
                                         PickTarget{"Top", 300.f, 150.f, {0.f, 5.f, -10.f}},
                                         PickTarget{"Bottom", 300.f, 350.f, {0.f, -5.f, -10.f}},
                                         PickTarget{"TopRightCorner", 480.f, 70.f, {9.f, 9.f, -10.f}}),
                         [](const auto& info) { return std::string{info.param.Name}; });

TEST_F(PickingSystemTest, AClickRequestsTheMeshInTheCenterOfThePixel) {
    Start();
    // The view is 400 pixels: half of a pixel is 0.0025.
    Click(100.f, 50.f);
    ASSERT_EQ(Registry.view<PickRequest>().size(), 1u);
    const auto topLeft{Registry.get<PickRequest>(Registry.view<PickRequest>().front())};
    EXPECT_EQ(topLeft.ViewportSize, glm::vec2(400.f, 400.f));
    EXPECT_NEAR(topLeft.Position.x, -0.9975f, 1e-5f);
    EXPECT_NEAR(topLeft.Position.y, 0.9975f, 1e-5f);
    Click(499.9f, 449.9f);
    const auto bottomRight{Registry.get<PickRequest>(Registry.view<PickRequest>().front())};
    EXPECT_NEAR(bottomRight.Position.x, 0.9975f, 1e-5f);
    EXPECT_NEAR(bottomRight.Position.y, -0.9975f, 1e-5f);
}

TEST_F(PickingSystemTest, TheRequestKeepsTheViewThatWasClicked) {
    Start();
    const auto view{Registry.get<ViewTransform>(CameraEntity).Value};
    const auto projection{Registry.get<Projection>(CameraEntity).Matrix};
    Click(300.f, 250.f);
    // The camera moves before the answer.
    Registry.get<ViewTransform>(CameraEntity).Value.Position = {9.f, 9.f, 9.f};
    Registry.get<Projection>(CameraEntity).Matrix = glm::mat4{2.f};
    const auto& request{Registry.get<PickRequest>(Registry.view<PickRequest>().front())};
    EXPECT_EQ(request.ViewTransform.Position, view.Position);
    EXPECT_EQ(request.ProjectionMatrix, projection);
}

TEST_F(PickingSystemTest, TheSelectionWaitsForTheAnswer) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto selected{Registry.create()};
    Start();
    EditorSelection::Select(Registry, selected);
    Click(300.f, 250.f);
    for (int frame{0}; frame < 3; ++frame) {
        Picking.Update();
        EXPECT_EQ(Selected(), selected);
    }
    Answer();
    Picking.Update();
    EXPECT_EQ(Selected(), entity);
}

TEST_F(PickingSystemTest, AnsweredRequestsAreDestroyed) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Start();
    ClickCenter();
    EXPECT_TRUE(Registry.view<PickRequest>().empty());
    EXPECT_TRUE(Registry.view<PickResult>().empty());
    // An answer is only used once.
    EditorSelection::Clear(Registry);
    Picking.Update();
    EXPECT_TRUE(Selected() == entt::null);
    EXPECT_TRUE(Registry.valid(entity));
}

TEST_F(PickingSystemTest, TheLastClickWins) {
    const auto left{MakeBoxNode(Registry, {-5.f, 0.f, -10.f})};
    const auto right{MakeBoxNode(Registry, {5.f, 0.f, -10.f})};
    Start();
    Click(200.f, 250.f);
    Click(400.f, 250.f);
    EXPECT_EQ(Registry.view<PickRequest>().size(), 1u);
    Answer();
    Picking.Update();
    EXPECT_EQ(Selected(), right);
    EXPECT_TRUE(Registry.valid(left));
}

TEST_F(PickingSystemTest, TheRequestsOfOthersAreLeftAlone) {
    Start();
    const auto other{Registry.create()};
    Registry.emplace<PickRequest>(other);
    ClickCenter();
    EXPECT_TRUE(Registry.valid(other));
    EXPECT_EQ(Registry.view<PickRequest>().size(), 1u);
}

TEST_F(PickingSystemTest, EntitiesDestroyedBeforeTheAnswerAreNotSelected) {
    const auto box{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto node{Registry.create()};
    Start();
    Click(300.f, 250.f);
    Registry.destroy(box);
    Answer();
    Picking.Update();
    EXPECT_TRUE(Selected() == entt::null);
    Click(300.f, 250.f);
    Answer(RaycastHit{node, 5.f});
    Registry.destroy(node);
    Picking.Update();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, MeshesAreNotPickedByTheirBox) {
    const auto node{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    SceneTesting::AddMeshEntity(Registry, node);
    Start();
    ClickCenter();
    EXPECT_TRUE(Selected() == entt::null) << "nothing is drawn there";
    ClickCenter(RaycastHit{node, 10.f});
    EXPECT_EQ(Selected(), node);
}

TEST_F(PickingSystemTest, TheClosestBetweenMeshAndBoxIsSelected) {
    const auto light{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto node{MakeBoxNode(Registry, {0.f, 0.f, -20.f}, 18.f)};
    SceneTesting::AddMeshEntity(Registry, node);
    Start();
    ClickCenter(RaycastHit{node, 15.f});
    EXPECT_EQ(Selected(), light);
    ClickCenter(RaycastHit{node, 5.f});
    EXPECT_EQ(Selected(), node);
}

TEST_F(PickingSystemTest, IgnoredClicksMakeNoRequests) {
    Start();
    Click(300.f, 250.f, GLFW_MOUSE_BUTTON_RIGHT);
    Click(50.f, 250.f);
    EXPECT_TRUE(Registry.view<PickRequest>().empty());
}

TEST_F(PickingSystemTest, FollowsTheCamera) {
    const auto entity{MakeBoxNode(Registry, {30.f, 0.f, 5.f})};
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
    camera.Position = {20.f, 0.f, 5.f};
    camera.Rotation = glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 1.f, 0.f});// looks down +X
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    Transforms.Update(Registry, Dispatcher);
    ClickCenter();
    EXPECT_EQ(Selected(), entity);
}

TEST_F(PickingSystemTest, FollowsTheAspectRatioOfTheViewport) {
    const auto entity{MakeBoxNode(Registry, {15.f, 0.f, -10.f}, 0.4f)};
    Start();
    Dispatcher.trigger<ScenePanelEvents::ScenePanelResizedEvent>({glm::vec2{800.f, 400.f}});
    auto& camera{Registry.get<Camera>(CameraEntity)};
    camera.AspectRatio = 2.f;
    Registry.get<Projection>(CameraEntity).Matrix = camera.GetProjectionMatrix();
    // The view now spans [-20, 20] horizontally.
    ClickAndUpdate(100.f + 400.f + 300.f, 250.f);
    EXPECT_EQ(Selected(), entity);
}

TEST_F(PickingSystemTest, OnlyLeftButtonPressesPick) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    Click(300.f, 250.f, GLFW_MOUSE_BUTTON_RIGHT);
    Click(300.f, 250.f, GLFW_MOUSE_BUTTON_MIDDLE);
    Click(300.f, 250.f, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
    Answer();
    Picking.Update();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, ClicksOutsideTheViewportKeepTheSelection) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    Start();
    EditorSelection::Select(Registry, entity);
    ClickAndUpdate(50.f, 250.f);
    ClickAndUpdate(600.f, 250.f);
    ClickAndUpdate(300.f, 20.f);
    ClickAndUpdate(300.f, 600.f);
    EXPECT_EQ(Selected(), entity);
}

TEST_F(PickingSystemTest, ClicksOnAnotherPanelOverTheViewportAreIgnored) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    Registry.ctx().get<ScenePanelInputState>().IsHovered = false;
    ClickCenter();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, ClicksAreIgnoredBeforeTheViewportExists) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    Registry.ctx().erase<ScenePanelInputState>();
    ClickCenter();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, ClicksAreIgnoredWhenTheViewportIsEmpty) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    Dispatcher.trigger<ScenePanelEvents::ScenePanelResizedEvent>({glm::vec2{0.f, 0.f}});
    ClickAndUpdate(100.f, 50.f);
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, GameCamerasDoNotPick) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    CameraFactory::CreateGameCamera(Registry, glm::vec3{0.f}, 90.f, 1.f, 0.1f, 100.f, CameraType::Perspective);
    Transforms.Init(Registry);
    Spatial.Init();
    ClickCenter();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, WorksWithoutAnOctree) {
    entt::registry registry{};
    entt::dispatcher dispatcher{};
    const PickingSystem picking{nullptr, dispatcher, registry};
    EXPECT_NO_FATAL_FAILURE(dispatcher.trigger<WindowsEvents::MousePressedEvent>({GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0.f, 0.f}));
}

TEST_F(PickingSystemTest, ThePickingRayIsHiddenByDefault) {
    EXPECT_FALSE(DebugDrawSettings{}.ShowPickingRay);
    // Neither call may try to draw: there is no OpenGL context here.
    EXPECT_NO_FATAL_FAILURE(Picking.DrawPickingRay());
    Registry.ctx().emplace<DebugDrawSettings>();
    EXPECT_NO_FATAL_FAILURE(Picking.DrawPickingRay());
}
