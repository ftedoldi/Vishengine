#pragma once

#include <entt/entt.hpp>

// Selects what was clicked, once the mesh under the cursor is known: the closest between the mesh and the bounding box.
// writes: SelectedTag, MeshPicking (resource), PendingSelection (resource)
namespace PickSelectionSystem {

void Update(entt::registry& registry);

}
