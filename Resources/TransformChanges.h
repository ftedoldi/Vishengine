#pragma once

#include <entt/entt.hpp>

#include <vector>

/**
 * \brief The entities whose world transform changed in the last update of the transforms, but for the mesh entities.
 *  They are written anew every time, and some may have been destroyed in the meantime.
 */
struct TransformChanges {
    std::vector<entt::entity> Entities{};
};
