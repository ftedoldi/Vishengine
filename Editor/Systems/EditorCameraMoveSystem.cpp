#include "EditorCameraMoveSystem.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Editor/Components/EditorCameraTag.h"
#include "Editor/Components/FlySpeed.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Core/TransformUtils.h"
#include "Editor/Resources/EditorCameraCapture.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Editor/Resources/ScenePanelInputState.h"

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

    const auto view{registry.view<FlySpeed, const RelativeTransform, const EditorCameraTag, const ActiveCameraTag>()};
    view.each([&](const entt::entity entity, FlySpeed& flySpeed, const RelativeTransform& relativeTransform) {
        auto relTransform{relativeTransform.Value};
        auto& speed{flySpeed.Value};
        bool changed{false};

        if (speedDelta != 0.f) {
            speed = glm::clamp(speed * std::pow(1.2f, speedDelta), 0.1f, 500.f);
        }

        // RMB held: mouse look. It starts from the current rotation, whoever set it.
        auto orientation{CoordUtils::GetPitchYaw(relTransform.Rotation)};
        if (rmb && mouseDelta != glm::vec2{0.f}) {
            constexpr float kSensitivity{0.15f};
            orientation.Yaw += mouseDelta.x * kSensitivity;
            orientation.Pitch = glm::clamp(orientation.Pitch - mouseDelta.y * kSensitivity, -89.f, 89.f);
            relTransform.Rotation = CoordUtils::MakeRotation(orientation);
            changed = true;
        }

        constexpr glm::vec3 up{0.f, 1.f, 0.f};
        const auto front{relTransform.Rotation * glm::vec3{0.f, 0.f, -1.f}};
        // Horizontal, even when looking straight up or down.
        const float yaw{glm::radians(orientation.Yaw)};
        const glm::vec3 right{std::cos(yaw), 0.f, std::sin(yaw)};

        // RMB held: WASD fly-through
        if (rmb) {
            const auto getAxis{[input](const int positiveKey, const int negativeKey) {
                return (input->IsKeyPressed(positiveKey) ? 1.f : 0.f) - (input->IsKeyPressed(negativeKey) ? 1.f : 0.f);
            }};
            const auto movement{front * getAxis(GLFW_KEY_W, GLFW_KEY_S) + right * getAxis(GLFW_KEY_D, GLFW_KEY_A) + up * getAxis(GLFW_KEY_E, GLFW_KEY_Q)};
            if (movement != glm::vec3{0.f}) {
                relTransform.Position += movement * speed * deltaTime;
                changed = true;
            }
        }

        // MMB held: pan (strafe + vertical). The camera moves in the direction of the mouse.
        if (mmb && mouseDelta != glm::vec2{0.f}) {
            relTransform.Position += (right * mouseDelta.x - up * mouseDelta.y) * speed * 0.005f;
            changed = true;
        }

        // Scroll: dolly along view direction
        if (scrollDelta != 0.f) {
            relTransform.Position += front * scrollDelta * speed * 0.5f;
            changed = true;
        }

        if (changed) {
            TransformUtils::SetRelativeTransform(registry, entity, relTransform);
        }
    });
}
