#pragma once

#include <entt/entt.hpp>

/**
 * \brief Selects what was clicked, when it is known: the closest thing under the cursor, or nothing where there is
 *  none.
 */
// writes: SelectedTag, MeshPicking (resource), PendingSelection (resource)
namespace PickSelectionSystem {

/**
 * \brief Changes the selection, if a click got its answer.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
