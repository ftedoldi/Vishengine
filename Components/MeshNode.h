#pragma once

#include "entt/entt.hpp"

#include <vector>

/**
 * \brief On a mesh entity: the node that it belongs to.
 */
struct MeshOwner {
    entt::entity Node{entt::null};
};

/**
 * \brief An object of the scene that is drawn, and the mesh entities that draw it. They belong to it, and are not in
 *  the hierarchy.
 */
struct MeshNode {

    std::vector<entt::entity> Meshes{};
};