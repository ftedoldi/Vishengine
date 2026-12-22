#pragma once

#include <entt/entt.hpp>

/**
 * \brief Starts to find what is under the cursor when the viewport is clicked. The user clicked on what the last frame
 *  drew: it must run before anything moves the camera.
 */
// reads: Camera, ViewTransform, Projection, EditorCameraTag, MeshNode, InputState (resource), ScenePanelInputState (resource),
//        Octree (resource)
// writes: MeshPicking (resource), PendingSelection (resource), ViewportClick (resource)
namespace PickRequestSystem {

/**
 * \brief Looks for a click in the input of the frame. The last one counts. Its ray is left in ViewportClick, which is
 *  empty in the frames without a click.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
