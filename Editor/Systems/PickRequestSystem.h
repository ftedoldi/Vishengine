#pragma once

#include <entt/entt.hpp>

// Turns the clicks in the viewport into requests to pick what is under the cursor: the mesh, with a PickRequest, and the closest
// of the entities without meshes (e.g. lights), by their bounding boxes.
// The view is the one the user clicked on, i.e. the one drawn by the previous frame: it must run before anything moves the camera.
// reads: MousePressedEvent, Camera, ViewTransform, Projection, EditorCameraTag, MeshNode, ScenePanelInputState (resource),
//         Octree (resource)
// writes: PickRequest, SelectionPick, PickingRay
namespace PickRequestSystem {

void Update(entt::registry& registry);

}
