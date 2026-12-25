#pragma once

#include <entt/entt.hpp>

/**
 * \brief On a view: what its debug layers show. A view without it shows them for its own viewpoint.
 */
struct DebugView {
    /**
     * \brief The entity whose frustum the culling view shows, the viewpoint of the view when it is not one.
     */
    entt::entity ShownCullingViewpoint{entt::null};
};
