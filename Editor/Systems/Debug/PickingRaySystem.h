#pragma once

#include <entt/entt.hpp>

/**
 * \brief Shows the ray of each click in the viewport for some seconds, when DebugShowFlags asks for it. It runs after
 *  PickRequestSystem, which says where the ray is. See Docs/Debug.md.
 */
// reads: ViewportClick (resource), DebugShowFlags (resource)
// writes: DebugLines (resource)
namespace PickingRaySystem {

/**
 * \brief Adds the ray of the click of this frame to the debug lines.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
