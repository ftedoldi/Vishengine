#pragma once

#include <entt/entt.hpp>

#include <vector>

// Parent/children links of the scene hierarchy (MeshNode entities, cameras, lights, empty entities).
// Mesh entities are not part of the hierarchy: they are owned by their MeshNode (see MeshNode::Meshes).
struct Relationship {
    entt::entity Parent{entt::null};

    std::vector<entt::entity> Children{};
};
