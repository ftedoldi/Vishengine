#pragma once

#include <entt/entt.hpp>

// Shows the ray of the last click, when asked.
// reads: PickingRay, DebugDrawSettings (resource)
// writes: DebugLine
namespace PickingRaySystem {

void Update(entt::registry& registry);

}
