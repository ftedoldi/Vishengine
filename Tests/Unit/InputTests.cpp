#include "Support/GlmTesting.h"
#include "Support/HeadlessWindowTest.h"
#include "Support/SceneTesting.h"

#include "Editor/Components/FlySpeed.h"
#include "Coordinates/CoordinateUtils.h"
#include "Core/InputManager.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Editor/Systems/EditorCameraMoveSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <string>

// ---------------------------------------------------------------------------------------------------------------------
// InputManager
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class InputManagerTest : public HeadlessWindowTest {
protected:
    void SetUp() override {
        HeadlessWindowTest::SetUp();
        Input = std::make_unique<InputManager>(Window);
    }

    void MoveMouse(const double x, const double y) const { glfwSetCursorPos(Window, x, y); }

    std::unique_ptr<InputManager> Input{};
};

}

TEST_F(InputManagerTest, ReportsPressedKeys) {
    EXPECT_FALSE(Input->Update().IsKeyPressed(GLFW_KEY_W));
    GlfwInput::Press(Window, GLFW_KEY_W);
    const auto state{Input->Update()};
    EXPECT_TRUE(state.IsKeyPressed(GLFW_KEY_W));
    EXPECT_FALSE(state.IsKeyPressed(GLFW_KEY_S));
    GlfwInput::Release(Window, GLFW_KEY_W);
    EXPECT_FALSE(Input->Update().IsKeyPressed(GLFW_KEY_W));
    EXPECT_TRUE(state.IsKeyPressed(GLFW_KEY_W)) << "a snapshot does not change during the frame";
}

TEST_F(InputManagerTest, ReportsPressedMouseButtons) {
    GlfwInput::PressMouse(Window, GLFW_MOUSE_BUTTON_RIGHT);
    const auto state{Input->Update()};
    EXPECT_TRUE(state.IsMouseButtonPressed(GLFW_MOUSE_BUTTON_RIGHT));
    EXPECT_FALSE(state.IsMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT));
    GlfwInput::ReleaseMouse(Window, GLFW_MOUSE_BUTTON_RIGHT);
    EXPECT_FALSE(Input->Update().IsMouseButtonPressed(GLFW_MOUSE_BUTTON_RIGHT));
}

TEST_F(InputManagerTest, MouseDeltaIsTheMovementBetweenTwoUpdates) {
    MoveMouse(100, 50);
    EXPECT_EQ(Input->Update().MouseDelta, glm::vec2(100.f, 50.f));
    MoveMouse(90, 70);
    EXPECT_EQ(Input->Update().MouseDelta, glm::vec2(-10.f, 20.f));
    EXPECT_EQ(Input->Update().MouseDelta, glm::vec2(0.f, 0.f));
}

TEST_F(InputManagerTest, TheInitialCursorPositionIsNotAMovement) {
    MoveMouse(300, 200);
    InputManager input{Window};
    EXPECT_EQ(input.Update().MouseDelta, glm::vec2(0.f, 0.f));
}

TEST_F(InputManagerTest, ScrollIsAccumulatedBetweenTwoUpdates) {
    GlfwInput::Scroll(Window, 1.0);
    GlfwInput::Scroll(Window, 2.5);
    GlfwInput::Scroll(Window, -0.5);
    EXPECT_FLOAT_EQ(Input->Update().ScrollDelta, 3.f);
    EXPECT_FLOAT_EQ(Input->Update().ScrollDelta, 0.f);
}

TEST_F(InputManagerTest, ScrollOfAnUnknownWindowIsIgnored) {
    InputManager::ScrollCallback(nullptr, 0.0, 5.0);
    EXPECT_FLOAT_EQ(Input->Update().ScrollDelta, 0.f);
}

TEST_F(InputManagerTest, ScrollAfterItWasDestroyedIsIgnored) {
    Input.reset();
    EXPECT_NO_FATAL_FAILURE(GlfwInput::Scroll(Window, 1.0));
}

TEST_F(InputManagerTest, EveryWindowHasItsOwnScroll) {
    auto* const otherWindow{glfwCreateWindow(100, 100, "Other", nullptr, nullptr)};
    InputManager other{otherWindow};
    GlfwInput::Scroll(otherWindow, 2.0);
    EXPECT_FLOAT_EQ(Input->Update().ScrollDelta, 0.f);
    EXPECT_FLOAT_EQ(other.Update().ScrollDelta, 2.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// EditorCameraMoveSystem
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class EditorCameraMoveTest : public InputManagerTest {
protected:
    void SetUp() override {
        InputManagerTest::SetUp();
        CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
        Speed() = 10.f;
        Registry.clear<TransformDirtyFlag>();
        HoverScene(true);
    }

    void HoverScene(const bool isHovered) { Registry.ctx().insert_or_assign(ScenePanelInputState{isHovered}); }

    // One frame of the game loop, as far as the camera is concerned: the transform system clears the dirty flags.
    void Frame(const float deltaTime = 0.1f) {
        Registry.clear<TransformDirtyFlag>();
        Registry.ctx().insert_or_assign(FrameTime{deltaTime});
        Registry.ctx().insert_or_assign(Input->Update());
        EditorCameraMoveSystem::Update(Registry);
    }

    void HoldRightButton() { GlfwInput::PressMouse(Window, GLFW_MOUSE_BUTTON_RIGHT); }

    float& Speed() { return Registry.get<FlySpeed>(CameraEntity).Value; }
    CoordUtils::PitchYaw Orientation() { return CoordUtils::GetPitchYaw(CameraTransform().Rotation); }
    glm::vec3 Front() { return CameraTransform().Rotation * glm::vec3{0.f, 0.f, -1.f}; }
    Transform& CameraTransform() { return Registry.get<RelativeTransform>(CameraEntity).Value; }
    bool IsDirty() { return Registry.all_of<TransformDirtyFlag>(CameraEntity); }

    entt::registry Registry{};
    entt::entity CameraEntity{};
};

}

TEST_F(EditorCameraMoveTest, DoesNothingWithoutInput) {
    Frame();
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3{0.f}, 0.f);
    EXPECT_FALSE(IsDirty());
}

struct FlyKey {
    const char* Name{};
    int Key{};
    glm::vec3 Direction{};
};

class EditorCameraFlyKeys : public EditorCameraMoveTest, public testing::WithParamInterface<FlyKey> {};

TEST_P(EditorCameraFlyKeys, MoveTheCameraWhileTheRightButtonIsHeld) {
    HoldRightButton();
    GlfwInput::Press(Window, GetParam().Key);
    Frame(0.5f);
    EXPECT_VEC3_NEAR(CameraTransform().Position, GetParam().Direction * 10.f * 0.5f, 1e-4f);
    EXPECT_TRUE(IsDirty());
}

TEST_P(EditorCameraFlyKeys, DoNothingWithoutTheRightButton) {
    GlfwInput::Press(Window, GetParam().Key);
    Frame(0.5f);
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3{0.f}, 0.f);
    EXPECT_FALSE(IsDirty());
}

INSTANTIATE_TEST_SUITE_P(AllKeys, EditorCameraFlyKeys,
                         testing::Values(FlyKey{"W", GLFW_KEY_W, {0.f, 0.f, -1.f}},
                                         FlyKey{"S", GLFW_KEY_S, {0.f, 0.f, 1.f}},
                                         FlyKey{"A", GLFW_KEY_A, {-1.f, 0.f, 0.f}},
                                         FlyKey{"D", GLFW_KEY_D, {1.f, 0.f, 0.f}},
                                         FlyKey{"E", GLFW_KEY_E, {0.f, 1.f, 0.f}},
                                         FlyKey{"Q", GLFW_KEY_Q, {0.f, -1.f, 0.f}}),
                         [](const auto& info) { return std::string{info.param.Name}; });

TEST_F(EditorCameraMoveTest, OppositeKeysCancelOut) {
    HoldRightButton();
    GlfwInput::Press(Window, GLFW_KEY_W);
    GlfwInput::Press(Window, GLFW_KEY_S);
    Frame();
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3{0.f}, 1e-5f);
}

TEST_F(EditorCameraMoveTest, MouseMovementTurnsTheCamera) {
    HoldRightButton();
    MoveMouse(600, 0);// 600 px * 0.15 degrees = 90 degrees to the right
    Frame();
    EXPECT_NEAR(Orientation().Yaw, 90.f, 1e-3f);
    EXPECT_VEC3_NEAR(Front(), glm::vec3(1.f, 0.f, 0.f), 1e-4f);
}

TEST_F(EditorCameraMoveTest, MovingTheMouseUpLooksUp) {
    HoldRightButton();
    MoveMouse(0, -200);
    Frame();
    EXPECT_NEAR(Orientation().Pitch, 30.f, 1e-2f);
    EXPECT_NEAR(Front().y, std::sin(glm::radians(30.f)), 1e-4f);
}

TEST_F(EditorCameraMoveTest, PitchIsLimited) {
    HoldRightButton();
    MoveMouse(0, -5000);
    Frame();
    EXPECT_NEAR(Orientation().Pitch, 89.f, 1e-2f);
    MoveMouse(0, 5000);
    Frame();
    EXPECT_NEAR(Orientation().Pitch, -89.f, 1e-2f);
}

TEST_F(EditorCameraMoveTest, TurnsFromARotationSetByOthers) {
    // E.g. from the Inspector: it looks to the right and a bit down.
    CameraTransform().Rotation = CoordUtils::MakeRotation({-20.f, 90.f});
    HoldRightButton();
    Frame();
    EXPECT_FALSE(IsDirty()) << "nothing moved";
    MoveMouse(100, 0);// 15 degrees
    Frame();
    EXPECT_NEAR(Orientation().Yaw, 105.f, 1e-2f);
    EXPECT_NEAR(Orientation().Pitch, -20.f, 1e-2f);
}

TEST_F(EditorCameraMoveTest, LookingAroundForLongDoesNotDrift) {
    HoldRightButton();
    CameraTransform().Rotation = CoordUtils::MakeRotation({40.f, 30.f});
    for (int i{0}; i < 1000; ++i) {
        MoveMouse(i % 2 == 0 ? 7.0 : 0.0, i % 2 == 0 ? 3.0 : 0.0);
        Frame();
    }
    EXPECT_NEAR(Orientation().Yaw, 30.f, 0.05f);
    EXPECT_NEAR(Orientation().Pitch, 40.f, 0.05f);
    EXPECT_NEAR(glm::length(CameraTransform().Rotation), 1.f, 1e-4f);
}

TEST_F(EditorCameraMoveTest, CanStrafeWhileLookingStraightDown) {
    CameraTransform().Rotation = CoordUtils::MakeRotation({-90.f, 0.f});
    HoldRightButton();
    GlfwInput::Press(Window, GLFW_KEY_D);
    Frame(1.f);
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3(10.f, 0.f, 0.f), 1e-2f);
}

TEST_F(EditorCameraMoveTest, FliesInTheDirectionItLooks) {
    HoldRightButton();
    MoveMouse(600, 0);
    GlfwInput::Press(Window, GLFW_KEY_W);
    Frame(1.f);
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3(10.f, 0.f, 0.f), 1e-3f);
}

TEST_F(EditorCameraMoveTest, MouseMovementWithoutButtonsIsIgnored) {
    MoveMouse(300, 300);
    Frame();
    EXPECT_NEAR(Orientation().Yaw, 0.f, 1e-3f);
    EXPECT_FALSE(IsDirty());
}

TEST_F(EditorCameraMoveTest, MiddleButtonPans) {
    GlfwInput::PressMouse(Window, GLFW_MOUSE_BUTTON_MIDDLE);
    MoveMouse(100, 40);
    Frame();
    // Pan speed = camera speed * 0.005; the camera moves in the direction of the mouse (whose Y axis points down).
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3(5.f, -2.f, 0.f), 1e-4f);
    EXPECT_TRUE(IsDirty());
}

TEST_F(EditorCameraMoveTest, WheelZooms) {
    GlfwInput::Scroll(Window, 2.0);
    Frame();
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3(0.f, 0.f, -10.f), 1e-4f);
    EXPECT_FLOAT_EQ(Speed(), 10.f);
    EXPECT_TRUE(IsDirty());
}

TEST_F(EditorCameraMoveTest, WheelChangesTheSpeedWhileFlying) {
    HoldRightButton();
    GlfwInput::Scroll(Window, 1.0);
    Frame();
    EXPECT_FLOAT_EQ(Speed(), 12.f);
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3{0.f}, 0.f);
}

TEST_F(EditorCameraMoveTest, SpeedIsLimited) {
    HoldRightButton();
    GlfwInput::Scroll(Window, 1000.0);
    Frame();
    EXPECT_FLOAT_EQ(Speed(), 500.f);
    GlfwInput::Scroll(Window, -1000.0);
    Frame();
    EXPECT_FLOAT_EQ(Speed(), 0.1f);
}

TEST_F(EditorCameraMoveTest, InputOutsideTheViewportIsIgnored) {
    HoverScene(false);
    HoldRightButton();
    GlfwInput::Press(Window, GLFW_KEY_W);
    GlfwInput::Scroll(Window, 1.0);
    MoveMouse(100, 0);
    Frame();
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3{0.f}, 0.f);
    EXPECT_NEAR(Orientation().Yaw, 0.f, 1e-3f);
    EXPECT_FALSE(IsDirty());
}

TEST_F(EditorCameraMoveTest, InputIsIgnoredBeforeTheViewportExists) {
    Registry.ctx().erase<ScenePanelInputState>();
    HoldRightButton();
    GlfwInput::Press(Window, GLFW_KEY_W);
    Frame();
    EXPECT_FALSE(IsDirty());
}

TEST_F(EditorCameraMoveTest, ADragContinuesOutsideTheViewport) {
    HoldRightButton();
    Frame();
    HoverScene(false);
    GlfwInput::Press(Window, GLFW_KEY_W);
    Frame(1.f);
    EXPECT_VEC3_NEAR(CameraTransform().Position, glm::vec3(0.f, 0.f, -10.f), 1e-3f);
}

TEST_F(EditorCameraMoveTest, ADragEndsWhenTheButtonIsReleased) {
    HoldRightButton();
    Frame();
    GlfwInput::ReleaseMouse(Window, GLFW_MOUSE_BUTTON_RIGHT);
    HoverScene(false);
    Frame();
    HoldRightButton();// pressed again, but outside the viewport this time
    GlfwInput::Press(Window, GLFW_KEY_W);
    Frame();
    EXPECT_FALSE(IsDirty());
}

TEST_F(EditorCameraMoveTest, OnlyTheActiveEditorCameraMoves) {
    const auto inactive{EditorCameraFactory::CreateEditorCamera(Registry, glm::vec3{0.f}, 45.f, 1.f, 0.1f, 100.f, CameraType::Perspective)};
    const auto game{CameraFactory::CreateGameCamera(Registry, glm::vec3{0.f}, 45.f, 1.f, 0.1f, 100.f, CameraType::Perspective)};
    Registry.emplace<ActiveCameraTag>(game);
    GlfwInput::Scroll(Window, 1.0);
    Frame();
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(inactive).Value.Position, glm::vec3{0.f}, 0.f);
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(game).Value.Position, glm::vec3{0.f}, 0.f);
    EXPECT_TRUE(IsDirty());
}

TEST_F(EditorCameraMoveTest, AcceptsACameraThatIsAlreadyDirty) {
    Registry.emplace<TransformDirtyFlag>(CameraEntity);
    GlfwInput::Scroll(Window, 1.0);
    Registry.ctx().insert_or_assign(FrameTime{0.1f});
    Registry.ctx().insert_or_assign(Input->Update());
    EditorCameraMoveSystem::Update(Registry);
    EXPECT_TRUE(IsDirty());
}

TEST_F(EditorCameraMoveTest, WorksWithoutItsResourcesAndCameras) {
    entt::registry registry{};
    EXPECT_NO_FATAL_FAILURE(EditorCameraMoveSystem::Update(registry));
    registry.ctx().emplace<InputState>();
    registry.ctx().emplace<FrameTime>();
    EXPECT_NO_FATAL_FAILURE(EditorCameraMoveSystem::Update(registry));
}
