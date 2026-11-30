#pragma once

#include "Box.h"
#include "Core/Raycaster.h"
#include "Frustum.h"
#include "entt/entity/entity.hpp"

#include <array>
#include <list>
#include <memory>
#include <optional>
#include <vector>

namespace OC {

// Each node of the octree can contain a full mesh. If the mesh is split between two nodes it will be put on the parent node.
struct Node {
    // The center point of the octree node.
    glm::vec3 Center{};

    // The half width of the octree node volume.
    glm::vec3 HalfWidth{};

    // The parent node.
    Node* Parent{};

    // The list of eight children nodes.
    std::array<std::unique_ptr<Node>, 8> Children{};

    // The list of objects contained at this node.
    // TODO: we sure this should be a list?
    std::list<entt::entity> Entities{};
};

}

class Octree {
public:
    void Init(entt::registry& registry, int32_t maxDepth);

    // Public entry point: inserts entity starting from the given node, down to the maximum depth of the tree.
    void InsertEntity(OC::Node* node, entt::entity entity, entt::registry& registry) const;

    void Update(entt::entity entity, entt::registry& registry);

    [[nodiscard]] std::optional<RaycastHit> Raycast(const Ray& ray, entt::registry& registry) const;

    [[nodiscard]] std::vector<entt::entity> QueryFrustum(const Frustum& frustum) const;

    [[nodiscard]] OC::Node* GetRootNode() const;

private:
    // Expand the octree root until it contains the given world space bounding box.
    void _expand(const Box& entityBox);

    void _shrink();

    int32_t _maxDepth{};

    std::unique_ptr<OC::Node> _rootNode{};
};
