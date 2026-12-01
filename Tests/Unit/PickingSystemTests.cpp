#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Components/DebugLine.h"
#include "Components/PickingComponents.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Editor/EditorSelection.h"
#include "DataStructures/Octree.h"
#include "Events/WindowEvents.h"
#include "Editor/Resources/DebugDrawSettings.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Systems/CameraSystem.h"
#include "Systems/DestroyEventsSystem.h"
#include "Editor/Systems/PickRequestSystem.h"
#include "Editor/Systems/PickSelectionSystem.h"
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
        auto& scenePanel{Registry.ctx().emplace<ScenePanelInputState>()};
        scenePanel.IsHovered = true;
        scenePanel.Position = {100.f, 50.f};
        scenePanel.Size = {400.f, 400.f};
        Registry.ctx().emplace<DebugDrawSettings>();
    }

    void Start() {
        CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
        Transforms.Init(Registry);
        SpatialSystem::Init(Registry);
    }

    void AddClick(const float x, const float y, const int button = GLFW_MOUSE_BUTTON_LEFT, const int action = GLFW_PRESS) {
        Registry.emplace<WindowsEvents::MousePressedEvent>(Registry.create(), button, action, x, y);
    }

    // The frame after a click, up to the renderer.
    void Click(const float x, const float y, const int button = GLFW_MOUSE_BUTTON_LEFT, const int action = GLFW_PRESS) {
        AddClick(x, y, button, action);
        PickRequestSystem::Update(Registry);
        DestroyEventsSystem::Update(Registry);
    }

    // Answers the pick requests, in place of the renderer.
    void Answer(const std::optional<RaycastHit>& meshHit = {}) {
        for (const auto request : Registry.view<PickRequest>()) {
            Registry.emplace_or_replace<PickResult>(request, meshHit);
        }
    }

    // A whole frame.
    void ClickAndUpdate(const float x, const float y, const std::optional<RaycastHit>& meshHit = {}) {
        Click(x, y);
        Answer(meshHit);
        PickSelectionSystem::Update(Registry);
    }

    void ClickCenter(const std::optional<RaycastHit>& meshHit = {}) { ClickAndUpdate(300.f, 250.f, meshHit); }

    entt::entity Selected() const { return EditorSelection::GetSelected(Registry); }

    entt::registry Registry{};
    TransformSystem Transforms{};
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
        PickSelectionSystem::Update(Registry);
        EXPECT_EQ(Selected(), selected);
    }
    Answer();
    PickSelectionSystem::Update(Registry);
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
    PickSelectionSystem::Update(Registry);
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
    PickSelectionSystem::Update(Registry);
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
    PickSelectionSystem::Update(Registry);
    EXPECT_TRUE(Selected() == entt::null);
    Click(300.f, 250.f);
    Answer(RaycastHit{node, 5.f});
    Registry.destroy(node);
    PickSelectionSystem::Update(Registry);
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
    Transforms.Update(Registry);
    ClickCenter();
    EXPECT_EQ(Selected(), entity);
}

TEST_F(PickingSystemTest, FollowsTheAspectRatioOfTheViewport) {
    const auto entity{MakeBoxNode(Registry, {15.f, 0.f, -10.f}, 0.4f)};
    Start();
    Registry.ctx().get<ScenePanelInputState>().Size = {800.f, 400.f};
    Registry.get<Projection>(CameraEntity).Matrix = Registry.get<Camera>(CameraEntity).GetProjectionMatrix(2.f);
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
    PickSelectionSystem::Update(Registry);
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
    Registry.ctx().get<ScenePanelInputState>().Size = {0.f, 0.f};
    ClickAndUpdate(100.f, 50.f);
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, GameCamerasDoNotPick) {
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    CameraFactory::CreateGameCamera(Registry, glm::vec3{0.f}, 90.f, 1.f, 0.1f, 100.f, CameraType::Perspective);
    Transforms.Init(Registry);
    SpatialSystem::Init(Registry);
    ClickCenter();
    EXPECT_TRUE(Selected() == entt::null);
}

TEST_F(PickingSystemTest, TheGizmoTakesTheClicks) {
    const auto entity{MakeBoxNode(Registry, {0.f, 0.f, -10.f})};
    const auto selected{Registry.create()};
    Start();
    EditorSelection::Select(Registry, selected);
    Registry.ctx().get<ScenePanelInputState>().IsGizmoActive = true;
    ClickCenter();
    EXPECT_EQ(Selected(), selected);
    Registry.ctx().get<ScenePanelInputState>().IsGizmoActive = false;
    ClickCenter();
    EXPECT_EQ(Selected(), entity);
}

TEST_F(PickingSystemTest, TheLastClickOfAFrameWins) {
    MakeBoxNode(Registry, {-5.f, 0.f, -10.f});
    const auto right{MakeBoxNode(Registry, {5.f, 0.f, -10.f})};
    Start();
    AddClick(200.f, 250.f);
    AddClick(400.f, 250.f);
    // Not a click on the viewport: it does not replace the last one.
    AddClick(400.f, 250.f, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
    PickRequestSystem::Update(Registry);
    EXPECT_EQ(Registry.view<PickRequest>().size(), 1u);
    Answer();
    PickSelectionSystem::Update(Registry);
    EXPECT_EQ(Selected(), right);
}

TEST_F(PickingSystemTest, ClicksLastOneFrame) {
    Start();
    Click(300.f, 250.f);
    EXPECT_TRUE(Registry.view<WindowsEvents::MousePressedEvent>().empty());
    Answer();
    PickSelectionSystem::Update(Registry);
    PickRequestSystem::Update(Registry);
    EXPECT_TRUE(Registry.view<PickRequest>().empty());
}

TEST_F(PickingSystemTest, WorksWithoutACamera) {
    SpatialSystem::Init(Registry);
    EXPECT_NO_FATAL_FAILURE(ClickCenter());
    EXPECT_TRUE(Registry.view<PickRequest>().empty());
}

TEST_F(PickingSystemTest, WorksWithoutItsResources) {
    entt::registry registry{};
    registry.emplace<WindowsEvents::MousePressedEvent>(registry.create(), GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0.f, 0.f);
    EXPECT_NO_FATAL_FAILURE(PickRequestSystem::Update(registry));
    EXPECT_NO_FATAL_FAILURE(PickSelectionSystem::Update(registry));
    EXPECT_NO_FATAL_FAILURE(DestroyEventsSystem::Update(registry));
}

TEST_F(PickingSystemTest, AnAnswerIsForgottenIfItsRequestIsDestroyed) {
    const auto selected{MakeBoxNode(Registry, {5.f, 0.f, -10.f})};
    MakeBoxNode(Registry, {0.f, 0.f, -10.f});
    Start();
    EditorSelection::Select(Registry, selected);
    Click(300.f, 250.f);
    Registry.destroy(Registry.view<PickRequest>().front());
    // Its identifier is used again, by somebody else.
    const auto other{Registry.create()};
    Registry.emplace<PickResult>(other);
    PickSelectionSystem::Update(Registry);
    EXPECT_EQ(Selected(), selected);
    EXPECT_TRUE(Registry.valid(other));
}

TEST_F(PickingSystemTest, ThePickingRayIsShownOnlyWhenAsked) {
    Start();
    Click(300.f, 250.f);
    EXPECT_TRUE(Registry.view<DebugLine>().empty()) << "hidden by default";

    Registry.ctx().get<DebugDrawSettings>().ShowPickingRay = true;
    Click(200.f, 250.f);
    Click(300.f, 250.f);
    ASSERT_EQ(Registry.view<DebugLine>().size(), 1u) << "only the last one";
    const auto& line{Registry.get<DebugLine>(Registry.view<DebugLine>().front())};
    EXPECT_VEC3_NEAR(line.Start, glm::vec3{0.f}, 1e-5f);
    EXPECT_NEAR(glm::length(line.End), 100.f, 1e-2f) << "up to the far plane";

    Registry.ctx().get<DebugDrawSettings>().ShowPickingRay = false;
    PickRequestSystem::Update(Registry);
    EXPECT_TRUE(Registry.view<DebugLine>().empty()) << "without waiting for a click";
}

TEST_F(PickingSystemTest, ThePickingRayComesBackIfItsEntityIsDestroyed) {
    Start();
    Registry.ctx().get<DebugDrawSettings>().ShowPickingRay = true;
    Click(300.f, 250.f);
    Registry.destroy(Registry.view<DebugLine>().front());
    Click(300.f, 250.f);
    EXPECT_EQ(Registry.view<DebugLine>().size(), 1u);
}

TEST_F(PickingSystemTest, ThePickingRayLeavesTheOtherLinesAlone) {
    Registry.emplace<DebugLine>(Registry.create());
    PickRequestSystem::Update(Registry);
    EXPECT_EQ(Registry.view<DebugLine>().size(), 1u);
}
