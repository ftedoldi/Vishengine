#pragma once

#include <entt/entt.hpp>

/**
 * \brief Starts to find what is under the cursor when the viewport is clicked. The user clicked on what the last frame
 *  drew: it must run before anything moves the camera.
 */
// reads: Camera, ViewTransform, Projection, EditorCameraTag, MeshNode, InputState (resource), ScenePanelInputState (resource),
//        DebugDrawSettings (resource), Octree (resource)
// writes: MeshPicking (resource), PendingSelection (resource), DebugLines (resource)
namespace PickRequestSystem {

/**
 * \brief Looks for a click in the input of the frame. The last one counts. Its ray is shown for a while, if
 *  DebugDrawSettings asks for it.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
