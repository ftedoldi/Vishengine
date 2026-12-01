#pragma once

#include <entt/entt.hpp>

// The entity whose DebugLine is the ray of the last click, when it is shown (see DebugDrawSettings).
struct PickingRayLine {
    entt::entity Entity{entt::null};
};
