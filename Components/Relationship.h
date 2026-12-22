#pragma once

#include <entt/entt.hpp>

#include <vector>

/**
 * \brief The parent and the children of an entity in the hierarchy of the scene. The mesh entities are not in it: they
 *  belong to their node, see MeshNode.
 */
struct Relationship {
    /**
     * \brief The parent of the entity, null when it has none.
     */
    entt::entity Parent{entt::null};

    std::vector<entt::entity> Children{};
};
