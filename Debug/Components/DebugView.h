#pragma once

#include <entt/entt.hpp>

/**
 * \brief On a view: what its debug layers show. A view without it shows them for its own viewpoint.
 */
struct DebugView {
    /**
     * \brief The viewpoint whose culling the view shows. When it is not one, the view shows its own.
     */
    entt::entity ShownCullingViewpoint{entt::null};
};
