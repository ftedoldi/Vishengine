#pragma once

#include "Box.h"
#include "Core/Raycaster.h"
#include "Frustum.h"

#include "entt/entity/entity.hpp"
#include "entt/entity/registry.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <vector>

namespace OC {

// An entity stored in a node. The box is stored along with it, so that the queries only touch the memory of the tree.
struct Entry {
    entt::entity Entity{entt::null};

    // World space bounds.
    Box Bounds{};
};

// A cube of space. An entity belongs to a node when its center is inside the cell of the node and it is not larger than the
// cell: it can stick out by half of its size, so everything in a node and in its descendants is inside its loose bounds,
// a cube twice as large as the cell. Unlike in a regular octree, an object across the border of two cells does not end up
// in a much larger one.
struct Node {
    // The center of the cell.
    glm::vec3 Center{};

    // Half the size of the cell.
    float HalfWidth{};

    // The parent node.
    Node* Parent{};

    // The children that exist: they are created when they are needed, and deleted when they are empty.
    std::array<Node*, 8> Children{};

    uint32_t ChildCount{0};

    // Number of entries in this node and in all its descendants.
    uint32_t SubtreeEntryCount{0};

    std::vector<Entry> Entries{};
};

// What contains everything in the node and in its descendants: a cube twice as large as the cell.
[[nodiscard]] Box GetLooseBounds(const Node& node);

}

// A loose octree, made for many moving entities: an entity that moves within its cell only updates its box.
// Nodes are split when they hold too many entries, and merged when they hold too few.
class Octree {
public:
    Octree() = default;

    // The nodes point at each other: the ones of a copy would point into the tree it was copied from.
    Octree(const Octree&) = delete;

    Octree& operator=(const Octree&) = delete;

    Octree(Octree&&) = delete;

    Octree& operator=(Octree&&) = delete;

#pragma region Entities

    // Inserts every entity with a BoundingBox and a WorldTransform. The smallest cells are 2^maxDepth times smaller than
    // the whole scene, as it is now.
    void Init(entt::registry& registry, int32_t maxDepth);

    // Inserts an entity with a BoundingBox and a WorldTransform, and adds its OctreeLocation.
    void Insert(entt::entity entity, entt::registry& registry);

    // Must be called when the bounds of an entity change.
    void Update(entt::entity entity, entt::registry& registry);

    // Updates many entities, each to the world box at the same index of bounds: faster than one by one. The entities that are not
    // in the octree are ignored.
    void Update(std::span<const entt::entity> entities, std::span<const Box> bounds, entt::registry& registry);

    // Takes an entity out of the tree. Its OctreeLocation must still exist, and is not removed.
    void Remove(entt::entity entity, entt::registry& registry);

#pragma endregion

#pragma region Queries

    // The closest entity whose bounds are hit by the ray.
    [[nodiscard]] std::optional<RaycastHit> Raycast(const Ray& ray, const entt::registry& registry) const;

    // The closest one among the entities that accept(entity) is true for.
    template<typename Accept>
        requires std::predicate<const Accept&, entt::entity>
    [[nodiscard]] std::optional<RaycastHit> Raycast(const Ray& ray, const entt::registry& registry, const Accept& accept) const;

    // The entities whose bounds are in the frustum.
    [[nodiscard]] std::vector<entt::entity> QueryFrustum(const Frustum& frustum) const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] const OC::Node* GetRootNode() const;

    [[nodiscard]] std::size_t GetNodeCount() const;

#pragma endregion

private:
    // The functions with a Locations parameter take the storage of the OctreeLocation components.

#pragma region Entries

    template<typename Locations>
    void _updateEntry(entt::entity entity, const Box& bounds, Locations& locations);

    // Inserts anywhere in the tree, expanding it if needed.
    template<typename Locations>
    void _insert(entt::entity entity, const Box& bounds, Locations& locations);

    // Inserts in node or in one of its descendants. The entity must belong to the cell of node.
    template<typename Locations>
    void _insertBelow(OC::Node* node, entt::entity entity, const Box& bounds, Locations& locations);

#pragma endregion

#pragma region Nodes

    // Moves the entries that are small enough to the children.
    template<typename Locations>
    void _split(OC::Node* node, Locations& locations);

    // Moves the entries of all the descendants to node, and deletes them.
    template<typename Locations>
    void _merge(OC::Node* node, Locations& locations);

    // Deletes or merges the nodes from node up to end (excluded; the root included when it is null) that hold too few entries.
    template<typename Locations>
    void _cleanUp(OC::Node* node, const OC::Node* end, Locations& locations);

    // Doubles the root until the entity belongs to its cell.
    template<typename Locations>
    void _expand(const Box& bounds, Locations& locations);

    void _shrink();

    // Whether an entity with these bounds can be stored in a child of node.
    [[nodiscard]] bool _fitsChild(const OC::Node& node, const Box& bounds) const;

    [[nodiscard]] OC::Node* _getOrCreateChild(OC::Node* node, glm::vec3 position);

    [[nodiscard]] OC::Node* _createNode();

    void _deleteNode(OC::Node* node);

#pragma endregion

    OC::Node* _rootNode{};

    float _minHalfWidth{};

    // The tree does not shrink below the size it started from.
    float _initialHalfWidth{};

    // Owns the nodes. Deleted ones are reused.
    std::deque<OC::Node> _nodes{};

    std::vector<OC::Node*> _freeNodes{};
};

#pragma region Queries

template<typename Accept>
    requires std::predicate<const Accept&, entt::entity>
std::optional<RaycastHit> Octree::Raycast(const Ray& ray, const entt::registry& registry, const Accept& accept) const {
    if (!_rootNode) {
        return std::nullopt;
    }

    struct NodeHit {
        const OC::Node* Node{};
        float Distance{};
    };
    // The closest node first.
    const auto isFarther{[](const NodeHit& a, const NodeHit& b) { return a.Distance > b.Distance; }};
    std::vector<NodeHit> nodesToVisit{};
    nodesToVisit.reserve(64);
    // The root may contain entities out of its bounds: it is always visited.
    nodesToVisit.push_back({_rootNode, 0.f});

    RaycastHit closestHit{};
    float closestDistance{ray.MaxDistance};
    while (!nodesToVisit.empty()) {
        std::ranges::pop_heap(nodesToVisit, isFarther);
        const auto [node, nodeDistance]{nodesToVisit.back()};
        nodesToVisit.pop_back();
        if (nodeDistance > closestDistance) {
            break;
        }

        for (const auto& entry : node->Entries) {
            const auto distance{Raycaster::IntersectBox(ray, entry.Bounds)};
            if (distance && *distance <= closestDistance && registry.valid(entry.Entity) && accept(entry.Entity)) {
                closestDistance = *distance;
                closestHit = RaycastHit{entry.Entity, *distance, ray.Origin + ray.Direction * *distance};
            }
        }

        for (const auto* const child : node->Children) {
            if (!child) {
                continue;
            }
            if (const auto distance{Raycaster::IntersectBox(ray, OC::GetLooseBounds(*child))}; distance && *distance <= closestDistance) {
                nodesToVisit.push_back({child, *distance});
                std::ranges::push_heap(nodesToVisit, isFarther);
            }
        }
    }

    if (closestHit.Entity == entt::null) {
        return std::nullopt;
    }
    return closestHit;
}

#pragma endregion
