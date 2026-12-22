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

/**
 * \brief An entity of the tree.
 */
struct Entry {
    entt::entity Entity{entt::null};

    /**
     * \brief The box of the entity, in the world.
     */
    Box Bounds{};
};

/**
 * \brief A cube of space, called cell, and the entities that have their center in it. They may stick out of the cell:
 *  see GetLooseBounds().
 */
struct Node {
    /**
     * \brief The center of the cell, in the world.
     */
    glm::vec3 Center{};

    /**
     * \brief Half the size of the cell.
     */
    float HalfWidth{};

    /**
     * \brief The parent of the node, null for the root.
     */
    Node* Parent{};

    /**
     * \brief The children, null where there is none.
     */
    std::array<Node*, 8> Children{};

    uint32_t ChildCount{0};

    /**
     * \brief How many entities are in the node and in all its descendants.
     */
    uint32_t SubtreeEntryCount{0};

    /**
     * \brief The entities of the node, without the ones of its descendants.
     */
    std::vector<Entry> Entries{};
};

/**
 * \brief Finds what contains all the entities of a node and of its descendants.
 * \param node The node. The root may also have entities that are out of these bounds.
 * \return A cube about twice as large as the cell, in the world.
 */
[[nodiscard]] Box GetLooseBounds(const Node& node);

}

/**
 * \brief Finds entities by where they are: the ones that a ray hits, the ones in a frustum. Made for many entities
 *  that move.
 */
class Octree {
public:
    Octree() = default;

    Octree(const Octree&) = delete;

    Octree& operator=(const Octree&) = delete;

    Octree(Octree&&) = delete;

    Octree& operator=(Octree&&) = delete;

#pragma region Entities

    /**
     * \brief Begins again from the scene: the tree has every entity with a BoundingBox and a WorldTransform.
     * \param registry The registry of the scene.
     * \param maxDepth How fine the tree is: its smallest cells are 2^maxDepth times smaller than the whole scene, as
     *  it is now.
     */
    void Init(entt::registry& registry, int32_t maxDepth);

    /**
     * \brief Adds an entity, which gets an OctreeLocation. Init() comes before.
     * \param entity An entity with a BoundingBox and a WorldTransform, which is not in the tree.
     * \param registry The registry of the scene.
     */
    void Insert(entt::entity entity, entt::registry& registry);

    /**
     * \brief Follows an entity whose bounds changed. Needed every time they do.
     * \param entity An entity of the tree.
     * \param registry The registry of the scene.
     */
    void Update(entt::entity entity, entt::registry& registry);

    /**
     * \brief Follows many entities whose bounds changed: faster than one by one.
     * \param entities The entities. The ones that are not in the tree are ignored.
     * \param bounds The box of each entity in the world, in the order of the entities.
     * \param registry The registry of the scene.
     */
    void Update(std::span<const entt::entity> entities, std::span<const Box> bounds, entt::registry& registry);

    /**
     * \brief Takes an entity out of the tree.
     * \param entity An entity that has an OctreeLocation, which is not removed. Nothing happens to one that is already
     *  out.
     * \param registry The registry of the scene.
     */
    void Remove(entt::entity entity, entt::registry& registry);

#pragma endregion

#pragma region Queries

    /**
     * \brief Finds the closest entity whose bounds are hit by a ray.
     * \param ray The ray, in the world.
     * \param registry The registry of the scene.
     * \return Where the ray enters the bounds of the entity, nothing when it hits none.
     */
    [[nodiscard]] std::optional<RaycastHit> Raycast(const Ray& ray, const entt::registry& registry) const;

    /**
     * \brief Finds the closest entity whose bounds are hit by a ray, among the ones that are accepted.
     * \tparam Accept A callable that takes an entity and returns whether it can be hit.
     * \param ray The ray, in the world.
     * \param registry The registry of the scene.
     * \param accept Tells whether an entity can be hit. The ray goes through the others.
     * \return Where the ray enters the bounds of the entity, nothing when it hits none.
     */
    template<typename Accept>
        requires std::predicate<const Accept&, entt::entity>
    [[nodiscard]] std::optional<RaycastHit> Raycast(const Ray& ray, const entt::registry& registry, const Accept& accept) const;

    /**
     * \brief Finds the entities whose bounds are in a frustum.
     * \param frustum The frustum, in the world.
     * \return The entities, in no particular order. A few that are just outside may be there.
     */
    [[nodiscard]] std::vector<entt::entity> QueryFrustum(const Frustum& frustum) const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Gives the root of the tree, for who wants to walk it.
     * \return The root, null before Init(). Valid until the tree changes.
     */
    [[nodiscard]] const OC::Node* GetRootNode() const;

    /**
     * \brief Tells how many nodes the tree has.
     * \return The number of nodes.
     */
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

    // Owns the nodes. Deleted ones are reused. They point at each other: the ones of a copy would point into the tree it was copied from.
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
