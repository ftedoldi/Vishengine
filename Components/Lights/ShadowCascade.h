#pragma once

#include <entt/entt.hpp>

#include <cstdint>

/**
 * \brief On a target that is a shadow map: which part of the view of the active camera it has the shadows of. Only the
 *  engine makes it, and it is seen from itself.
 */
struct ShadowCascade {
    /**
     * \brief The directional light that casts the shadows.
     */
    entt::entity Light{entt::null};

    /**
     * \brief 0 for the part that is nearest to the camera. Less than VE::Scene::ShadowCascadeCount.
     */
    uint32_t Index{};
};
