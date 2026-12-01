#pragma once

#include "entt/entt.hpp"

#include <vector>

// On the mesh entities: the node that owns them (see MeshNode::Meshes).
struct MeshOwner {
    entt::entity Node{entt::null};
};

struct MeshNode {

    std::vector<entt::entity> Meshes{};
};