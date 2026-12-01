#pragma once

#include <entt/entt.hpp>

// Moves the active editor camera with the mouse and the keyboard, while the viewport is used.
// A class because it remembers the drags that started in the viewport.
// reads: ActiveCameraTag, EditorCameraTag, InputState (resource), FrameTime (resource), ScenePanelInputState (resource)
// writes: FlySpeed, RelativeTransform, TransformDirtyFlag
class EditorCameraMoveSystem {
public:
    void Update(entt::registry& registry);

private:
    // The mouse buttons that went down in the viewport: their drag goes on until they are released, even out of it.
    bool _isRightButtonCaptured{false};

    bool _isMiddleButtonCaptured{false};
};
