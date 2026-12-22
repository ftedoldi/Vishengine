#pragma once

#include <entt/entt.hpp>

/**
 * \brief Moves the active camera of the editor with the mouse and the keyboard, while the viewport is used. A drag
 *  that starts in the viewport goes on out of it.
 */
// reads: ActiveCameraTag, EditorCameraTag, InputState (resource), FrameTime (resource), ScenePanelInputState (resource)
// writes: FlySpeed, RelativeTransform, TransformDirtyFlag
class EditorCameraMoveSystem {
public:
    /**
     * \brief Moves the camera by the input of the frame.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

private:
    // The mouse buttons that went down in the viewport: their drag goes on until they are released, even out of it.
    bool _isRightButtonCaptured{false};

    bool _isMiddleButtonCaptured{false};
};
