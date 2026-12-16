#pragma once

#include <entt/entt.hpp>

// Starts to pick what is under the cursor when the viewport is clicked: it requests the mesh, and finds the closest of the entities
// without meshes (e.g. lights), by their bounding boxes.
// The view is the one the user clicked on, i.e. the one drawn by the previous frame: it must run before anything moves the camera.
// Also says along which ray the click picks, in ViewportClick.
// reads: Camera, ViewTransform, Projection, EditorCameraTag, MeshNode, InputState (resource), ScenePanelInputState (resource),
//        Octree (resource)
// writes: MeshPicking (resource), PendingSelection (resource), ViewportClick (resource)
namespace PickRequestSystem {

void Update(entt::registry& registry);

}
