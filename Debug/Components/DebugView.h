#pragma once

#include <entt/entt.hpp>

// On a render target: what its debug layers show. A target without it shows them for its own viewpoint.
struct DebugView {
    // The layer DebugFrustumIntersections colors each mesh by whether the frustum of this entity keeps it. When null, or not a
    // viewpoint, it is the viewpoint of the target.
    entt::entity ShownCullingViewpoint{entt::null};
};
