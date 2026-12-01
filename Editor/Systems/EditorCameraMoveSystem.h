#pragma once

#include <entt/entt.hpp>

// Moves the active editor camera with the mouse and the keyboard, while the viewport is used.
// reads: ActiveCameraTag, EditorCameraTag, InputState, FrameTime, ScenePanelInputState (resources)
// writes: FlySpeed, RelativeTransform, TransformDirtyFlag, EditorCameraCapture (resource)
namespace EditorCameraMoveSystem {

void Update(entt::registry& registry);

}
