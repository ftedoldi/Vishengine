#pragma once

#include <entt/entt.hpp>

/**
 * \brief On a render target: what its debug layers show. A target without it shows them for its own viewpoint.
 */
struct DebugView {
    /**
     * \brief The entity whose frustum the culling view shows, the viewpoint of the target when it is not a viewpoint.
     */
    entt::entity ShownCullingViewpoint{entt::null};
};
