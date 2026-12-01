#include "EditorCameraMoveSystem.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/Camera/EditorCameraTag.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Resources/EditorCameraCapture.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/ScenePanelInputState.h"

#include "glm/gtc/quaternion.hpp"

#include <cmath>

void EditorCameraMoveSystem::Update(entt::registry& registry) {
    // Created by the first update. Before looking for the others: adding a resource can move them.
    auto& capture{registry.ctx().emplace<EditorCameraCapture>()};
    const auto* const input{registry.ctx().find<const InputState>()};
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    if (!input || !frameTime) {
        return;
    }
    const float deltaTime{frameTime->DeltaSeconds};
    const glm::vec2 mouseDelta{input->MouseDelta};
    const float rawScrollDelta{input->ScrollDelta};
    const bool rmbDown{input->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_RIGHT)};
    const bool mmbDown{input->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_MIDDLE)};

    const auto* const scenePanel{registry.ctx().find<const ScenePanelInputState>()};
    const bool sceneHovered{scenePanel != nullptr && scenePanel->IsHovered};

    // Capture a drag if the button went down while the scene panel was hovered;
    // keep it captured until the button is released, even if the cursor leaves.
    if (!rmbDown) {
        capture.RightButton = false;
    } else if (!capture.RightButton && sceneHovered) {
        capture.RightButton = true;
    }
    if (!mmbDown) {
        capture.MiddleButton = false;
    } else if (!capture.MiddleButton && sceneHovered) {
        capture.MiddleButton = true;
    }

    const bool rmb{rmbDown && capture.RightButton};
    const bool mmb{mmbDown && capture.MiddleButton};
    // While flying the wheel changes the speed (the cursor may have left the viewport); otherwise it zooms.
    const float speedDelta{rmb ? rawScrollDelta : 0.f};
    const float scrollDelta{!rmb && sceneHovered ? rawScrollDelta : 0.f};

    const auto view{registry.view<Camera, RelativeTransform, const EditorCameraTag, const ActiveCameraTag>()};
    view.each([&](const entt::entity entity, Camera& camera, RelativeTransform& relativeTransform) {
        auto& relTransform{relativeTransform.Value};
        bool changed{false};

        if (speedDelta != 0.f) {
            camera.Speed = glm::clamp(camera.Speed * std::pow(1.2f, speedDelta), 0.1f, 500.f);
        }

        // RMB held: mouse look + WASD fly-through
        if (rmb) {
            constexpr float kSensitivity{0.15f};
            camera.YawAngle += mouseDelta.x * kSensitivity;
            camera.PitchAngle -= mouseDelta.y * kSensitivity;
            camera.PitchAngle = glm::clamp(camera.PitchAngle, -89.f, 89.f);

            const float yawRad{glm::radians(camera.YawAngle)};
            const float pitchRad{glm::radians(camera.PitchAngle)};
            const glm::quat yawQ{glm::angleAxis(-yawRad, glm::vec3{0.f, 1.f, 0.f})};
            const glm::quat pitchQ{glm::angleAxis(pitchRad, glm::vec3{1.f, 0.f, 0.f})};
            relTransform.Rotation = yawQ * pitchQ;
            camera.Front = glm::normalize(relTransform.Rotation * glm::vec3{0.f, 0.f, -1.f});

            const glm::vec3 right{glm::normalize(glm::cross(camera.Front, camera.Up))};
            if (input->IsKeyPressed(GLFW_KEY_W)) {
                relTransform.Position += camera.Front * camera.Speed * deltaTime;
            }
            if (input->IsKeyPressed(GLFW_KEY_S)) {
                relTransform.Position -= camera.Front * camera.Speed * deltaTime;
            }
            if (input->IsKeyPressed(GLFW_KEY_A)) {
                relTransform.Position -= right * camera.Speed * deltaTime;
            }
            if (input->IsKeyPressed(GLFW_KEY_D)) {
                relTransform.Position += right * camera.Speed * deltaTime;
            }
            if (input->IsKeyPressed(GLFW_KEY_E)) {
                relTransform.Position += camera.Up * camera.Speed * deltaTime;
            }
            if (input->IsKeyPressed(GLFW_KEY_Q)) {
                relTransform.Position -= camera.Up * camera.Speed * deltaTime;
            }

            changed = true;
        }

        // MMB held: pan (strafe + vertical). The camera moves in the direction of the mouse.
        if (mmb) {
            const float panSpeed{camera.Speed * 0.005f};
            const glm::vec3 right{glm::normalize(glm::cross(camera.Front, camera.Up))};
            relTransform.Position += right     * mouseDelta.x * panSpeed;
            relTransform.Position -= camera.Up * mouseDelta.y * panSpeed;
            changed = true;
        }

        // Scroll: dolly along view direction
        if (scrollDelta != 0.f) {
            relTransform.Position += camera.Front * scrollDelta * camera.Speed * 0.5f;
            changed = true;
        }

        if (changed) {
            registry.emplace_or_replace<TransformDirtyFlag>(entity);
        }
    });
}
