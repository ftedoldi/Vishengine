#pragma once

#include <entt/entt.hpp>

// Discards the events of the frame, once every system had a chance to see them.
// writes: TransformChanges (resource)
namespace DestroyEventsSystem {

void Update(entt::registry& registry);

}
