#pragma once

#include <entt/entt.hpp>

// When DebugShowFlags::PickingRay is on, shows the ray of each click in the viewport for some seconds. After PickRequestSystem,
// which says where it is. See Docs/Debug.md.
// reads: ViewportClick (resource), DebugShowFlags (resource)
// writes: DebugLines (resource)
namespace PickingRaySystem {

void Update(entt::registry& registry);

}
