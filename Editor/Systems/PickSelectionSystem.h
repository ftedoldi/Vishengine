#pragma once

#include <entt/entt.hpp>

// Selects what was clicked, once the PickRequest of the click has been answered: the closest between the mesh and the bounding box.
// The answered request is destroyed.
// reads: SelectionPick, PickResult
// writes: SelectedTag
namespace PickSelectionSystem {

void Update(entt::registry& registry);

}
