#include "Octree.h"

#include "Box.h"
#include "Components/BoundingBox.h"
#include "Components/OctreeLocation.h"
#include "Components/Transforms/WorldTransform.h"
#include "Components/WorldBoundingBox.h"
#include "Coordinates/CoordinateUtils.h"
#include "Frustum.h"

#include "entt/entity/registry.hpp"
#include "glm/common.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace {

// A leaf with more entries than this is split.
constexpr std::size_t MaxLeafEntries{16};

// A node whose subtree has no more entries than this becomes a leaf. Well below MaxLeafEntries, so that a few entities going
// back and forth do not split and merge the same node over and over.
constexpr uint32_t MaxMergedEntries{6};

// Twice the cell, and a little more for the rounding errors.
constexpr float LooseFactor{2.001f};

// Beyond this (or not finite) an entity has no meaningful place in the tree: it is kept in the root, without expanding it.
constexpr float MaxCoordinate{1e15f};

bool IsValid(const Box& bounds) {
    for (int i{0}; i < 3; ++i) {
        // Also false for NaN.
        if (!(std::abs(bounds.Min[i]) < MaxCoordinate) || !(std::abs(bounds.Max[i]) < MaxCoordinate)) {
            return false;
        }
    }
    return true;
}

float GetMaxExtent(const Box& bounds) {
    const auto extent{bounds.GetExtent()};
    return std::max({extent.x, extent.y, extent.z});
}

bool IsCenterInCell(const OC::Node& node, const glm::vec3& center) {
    const auto distance{glm::abs(center - node.Center)};
    return distance.x <= node.HalfWidth && distance.y <= node.HalfWidth && distance.z <= node.HalfWidth;
}

// Whether an entity with these bounds can be stored in node.
bool BelongsTo(const OC::Node& node, const Box& bounds) {
    return GetMaxExtent(bounds) <= node.HalfWidth && IsCenterInCell(node, bounds.GetCenter());
}

Box GetLooseBounds(const OC::Node& node) {
    return Box::FromCenterHalfWidth(node.Center, glm::vec3{node.HalfWidth * LooseFactor});
}

int GetOctant(const OC::Node& node, const glm::vec3& position) {
    return (position.x > node.Center.x ? 1 : 0) | (position.y > node.Center.y ? 2 : 0) | (position.z > node.Center.z ? 4 : 0);
}

glm::vec3 GetOctantCenter(const OC::Node& node, const int octant) {
    const float offset{node.HalfWidth * 0.5f};
    return node.Center + glm::vec3{(octant & 1) ? offset : -offset, (octant & 2) ? offset : -offset, (octant & 4) ? offset : -offset};
}

Box GetBounds(const entt::entity entity, entt::registry& registry) {
    const auto* const worldBoundingBox{registry.try_get<WorldBoundingBox>(entity)};
    return worldBoundingBox ? worldBoundingBox->Box : CoordUtils::ComputeWorldSpaceBox(entity, registry);
}

void CollectAll(const OC::Node& node, std::vector<entt::entity>& result) {
    for (const auto& entry : node.Entries) {
        result.push_back(entry.Entity);
    }
    for (const auto* const child : node.Children) {
        if (child) {
            CollectAll(*child, result);
        }
    }
}

void CollectInFrustum(const OC::Node& node, const Frustum& frustum, std::vector<entt::entity>& result) {
    for (const auto& entry : node.Entries) {
        if (FrustumUtils::IntersectsFrustum(entry.Bounds, frustum)) {
            result.push_back(entry.Entity);
        }
    }
    for (const auto* const child : node.Children) {
        if (!child) {
            continue;
        }
        switch (FrustumUtils::ClassifyAABB(GetLooseBounds(*child), frustum)) {
            case FrustumUtils::Intersection::Outside:
                break;
            case FrustumUtils::Intersection::Partial:
                CollectInFrustum(*child, frustum, result);
                break;
            case FrustumUtils::Intersection::Inside:
                CollectAll(*child, result);
                break;
        }
    }
}

}

// ---------------------------------------------------------------------------------------------------------------------
// Public functions
// ---------------------------------------------------------------------------------------------------------------------

void Octree::Init(entt::registry& registry, const int32_t maxDepth) {
    _nodes.clear();
    _freeNodes.clear();

    Box sceneBoundingBox{glm::vec3{std::numeric_limits<float>::max()}, glm::vec3{std::numeric_limits<float>::lowest()}};
    const auto boundingBoxView{registry.view<BoundingBox, WorldTransform>()};
    bool isEmpty{true};
    for (const auto entity : boundingBoxView) {
        const auto bounds{CoordUtils::ComputeWorldSpaceBox(entity, registry)};
        if (IsValid(bounds)) {
            sceneBoundingBox.Min = glm::min(sceneBoundingBox.Min, bounds.Min);
            sceneBoundingBox.Max = glm::max(sceneBoundingBox.Max, bounds.Max);
            isEmpty = false;
        }
    }
    // An empty scene starts from a default volume, the octree expands as entities are added.
    if (isEmpty) {
        constexpr float defaultHalfWidth{10.f};
        sceneBoundingBox = Box{glm::vec3{-defaultHalfWidth}, glm::vec3{defaultHalfWidth}};
    }

    // Cubic cells, with a volume even if the scene is a single point.
    constexpr float minRootHalfWidth{0.01f};
    _rootNode = _createNode();
    _rootNode->Center = sceneBoundingBox.GetCenter();
    _rootNode->HalfWidth = std::max(GetMaxExtent(sceneBoundingBox), minRootHalfWidth);
    _initialHalfWidth = _rootNode->HalfWidth;
    _minHalfWidth = std::ldexp(_rootNode->HalfWidth, -std::max(maxDepth, 0));

    auto& locations{registry.storage<OctreeLocation>()};
    for (const auto entity : boundingBoxView) {
        registry.emplace_or_replace<OctreeLocation>(entity);
        _insert(entity, CoordUtils::ComputeWorldSpaceBox(entity, registry), locations);
    }
}

void Octree::Insert(const entt::entity entity, entt::registry& registry) {
    assert(_rootNode);
    registry.emplace<OctreeLocation>(entity);
    _insert(entity, GetBounds(entity, registry), registry.storage<OctreeLocation>());
}

void Octree::Update(const entt::entity entity, entt::registry& registry) {
    _updateEntry(entity, GetBounds(entity, registry), registry.storage<OctreeLocation>());
}

void Octree::Update(const std::span<const entt::entity> entities, entt::registry& registry) {
    auto& locations{registry.storage<OctreeLocation>()};
    const auto& worldBoundingBoxes{registry.storage<WorldBoundingBox>()};
    for (const auto entity : entities) {
        if (locations.contains(entity)) {
            _updateEntry(entity, worldBoundingBoxes.contains(entity) ? worldBoundingBoxes.get(entity).Box : CoordUtils::ComputeWorldSpaceBox(entity, registry), locations);
        }
    }
}

void Octree::Remove(const entt::entity entity, entt::registry& registry) {
    auto& locations{registry.storage<OctreeLocation>()};
    const auto location{locations.get(entity)};
    if (!location.Node) {
        return;
    }
    _removeEntry(location.Node, location.Index, locations);
    for (auto* node{location.Node}; node; node = node->Parent) {
        --node->SubtreeEntryCount;
    }
    _cleanUp(location.Node, nullptr, locations);
    locations.get(entity) = OctreeLocation{};
    _shrink();
}

std::optional<RaycastHit> Octree::Raycast(const Ray& ray, entt::registry& registry, const std::function<bool(entt::entity)>& accept) const {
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
            if (distance && *distance <= closestDistance && registry.valid(entry.Entity) && (!accept || accept(entry.Entity))) {
                closestDistance = *distance;
                closestHit = RaycastHit{entry.Entity, *distance, ray.Origin + ray.Direction * *distance};
            }
        }

        for (const auto* const child : node->Children) {
            if (!child) {
                continue;
            }
            if (const auto distance{Raycaster::IntersectBox(ray, GetLooseBounds(*child))}; distance && *distance <= closestDistance) {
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

std::vector<entt::entity> Octree::QueryFrustum(const Frustum& frustum) const {
    std::vector<entt::entity> result{};
    if (_rootNode) {
        CollectInFrustum(*_rootNode, frustum, result);
    }
    return result;
}

const OC::Node* Octree::GetRootNode() const {
    return _rootNode;
}

std::size_t Octree::GetNodeCount() const {
    return _nodes.size() - _freeNodes.size();
}

// ---------------------------------------------------------------------------------------------------------------------
// Entries
// ---------------------------------------------------------------------------------------------------------------------

template<typename Locations>
void Octree::_updateEntry(const entt::entity entity, const Box& bounds, Locations& locations) {
    const auto [node, index]{locations.get(entity)};
    assert(node && index < node->Entries.size() && node->Entries[index].Entity == entity);

    const bool isValid{IsValid(bounds)};
    const bool belongs{isValid && BelongsTo(*node, bounds)};
    // The common case: it is still in the right place. (An invalid entity can only be in the root.)
    if ((belongs && (node->ChildCount == 0 || !_fitsChild(*node, bounds))) || (!isValid && node == _rootNode)) {
        node->Entries[index].Bounds = bounds;
        return;
    }

    // The closest ancestor it belongs to, if any.
    auto* ancestor{isValid ? node : nullptr};
    while (ancestor && !BelongsTo(*ancestor, bounds)) {
        ancestor = ancestor->Parent;
    }

    _removeEntry(node, index, locations);
    for (auto* parent{node}; parent; parent = parent->Parent) {
        --parent->SubtreeEntryCount;
        if (parent == ancestor) {
            break;
        }
    }
    _cleanUp(node, ancestor, locations);

    if (ancestor) {
        _insertBelow(ancestor, entity, bounds, locations);
    } else {
        _insert(entity, bounds, locations);
    }
    _shrink();
}

template<typename Locations>
void Octree::_insert(const entt::entity entity, const Box& bounds, Locations& locations) {
    if (!IsValid(bounds)) {
        ++_rootNode->SubtreeEntryCount;
        _addEntry(_rootNode, OC::Entry{entity, bounds}, locations);
        return;
    }
    _expand(bounds, locations);
    _insertBelow(_rootNode, entity, bounds, locations);
}

template<typename Locations>
void Octree::_insertBelow(OC::Node* node, const entt::entity entity, const Box& bounds, Locations& locations) {
    const auto center{bounds.GetCenter()};
    while (true) {
        ++node->SubtreeEntryCount;
        const bool isLeaf{node->ChildCount == 0};
        if (!_fitsChild(*node, bounds) || (isLeaf && node->Entries.size() < MaxLeafEntries)) {
            _addEntry(node, OC::Entry{entity, bounds}, locations);
            return;
        }
        if (isLeaf) {
            _split(node, locations);
        }
        node = _getOrCreateChild(node, center);
    }
}

template<typename Locations>
void Octree::_addEntry(OC::Node* const node, const OC::Entry& entry, Locations& locations) const {
    locations.get(entry.Entity) = OctreeLocation{node, static_cast<uint32_t>(node->Entries.size())};
    node->Entries.push_back(entry);
}

template<typename Locations>
void Octree::_removeEntry(OC::Node* const node, const uint32_t index, Locations& locations) const {
    // The last entry takes its place.
    if (index + 1 < node->Entries.size()) {
        node->Entries[index] = node->Entries.back();
        // Entities destroyed behind the back of the octree have no location any more.
        if (const auto moved{node->Entries[index].Entity}; locations.contains(moved)) {
            locations.get(moved).Index = index;
        }
    }
    node->Entries.pop_back();
}

// ---------------------------------------------------------------------------------------------------------------------
// Nodes
// ---------------------------------------------------------------------------------------------------------------------

template<typename Locations>
void Octree::_split(OC::Node* const node, Locations& locations) {
    std::size_t keptCount{0};
    for (std::size_t i{0}; i < node->Entries.size(); ++i) {
        const auto entry{node->Entries[i]};
        // Not the entities that are out of the cell (in the root) or that no longer exist.
        if (_fitsChild(*node, entry.Bounds) && locations.contains(entry.Entity)) {
            auto* const child{_getOrCreateChild(node, entry.Bounds.GetCenter())};
            ++child->SubtreeEntryCount;
            _addEntry(child, entry, locations);
        } else {
            if (locations.contains(entry.Entity)) {
                locations.get(entry.Entity).Index = static_cast<uint32_t>(keptCount);
            }
            node->Entries[keptCount++] = entry;
        }
    }
    node->Entries.resize(keptCount);
}

template<typename Locations>
void Octree::_merge(OC::Node* const node, Locations& locations) {
    for (auto*& child : node->Children) {
        if (!child) {
            continue;
        }
        _merge(child, locations);
        for (const auto& entry : child->Entries) {
            if (locations.contains(entry.Entity)) {
                _addEntry(node, entry, locations);
            } else {
                node->Entries.push_back(entry);
            }
        }
        _deleteNode(child);
        child = nullptr;
    }
    node->ChildCount = 0;
}

template<typename Locations>
void Octree::_cleanUp(OC::Node* node, const OC::Node* const end, Locations& locations) {
    while (node && node != end) {
        auto* const parent{node->Parent};
        // The root is never deleted.
        if (node->SubtreeEntryCount == 0 && parent) {
            assert(node->ChildCount == 0);
            parent->Children[static_cast<std::size_t>(GetOctant(*parent, node->Center))] = nullptr;
            --parent->ChildCount;
            _deleteNode(node);
        } else if (node->ChildCount > 0 && node->SubtreeEntryCount <= MaxMergedEntries) {
            _merge(node, locations);
        }
        node = parent;
    }
}

template<typename Locations>
void Octree::_expand(const Box& bounds, Locations& locations) {
    while (!BelongsTo(*_rootNode, bounds)) {
        // The new root is twice as large, towards the entity; the old one is one of its octants.
        const auto center{bounds.GetCenter()};
        auto* const oldRoot{_rootNode};
        auto* const newRoot{_createNode()};
        newRoot->HalfWidth = oldRoot->HalfWidth * 2.f;
        for (int i{0}; i < 3; ++i) {
            newRoot->Center[i] = oldRoot->Center[i] + (center[i] > oldRoot->Center[i] ? oldRoot->HalfWidth : -oldRoot->HalfWidth);
        }
        _rootNode = newRoot;

        // The entities without a place in the tree are always in the root.
        for (uint32_t i{0}; i < oldRoot->Entries.size();) {
            const auto entry{oldRoot->Entries[i]};
            if (BelongsTo(*oldRoot, entry.Bounds)) {
                ++i;
                continue;
            }
            _removeEntry(oldRoot, i, locations);
            --oldRoot->SubtreeEntryCount;
            ++newRoot->SubtreeEntryCount;
            if (locations.contains(entry.Entity)) {
                _addEntry(newRoot, entry, locations);
            } else {
                newRoot->Entries.push_back(entry);
            }
        }

        if (oldRoot->SubtreeEntryCount == 0) {
            _deleteNode(oldRoot);
        } else {
            newRoot->SubtreeEntryCount += oldRoot->SubtreeEntryCount;
            newRoot->Children[static_cast<std::size_t>(GetOctant(*newRoot, oldRoot->Center))] = oldRoot;
            newRoot->ChildCount = 1;
            oldRoot->Parent = newRoot;
        }
    }
}

void Octree::_shrink() {
    while (_rootNode->HalfWidth > _initialHalfWidth * 1.001f) {
        if (_rootNode->ChildCount == 1 && _rootNode->Entries.empty()) {
            // Everything is in one child: it becomes the root.
            auto* const child{*std::ranges::find_if(_rootNode->Children, [](const OC::Node* const node) { return node != nullptr; })};
            _deleteNode(_rootNode);
            child->Parent = nullptr;
            _rootNode = child;
        } else if (_rootNode->ChildCount == 0) {
            // A leaf takes the place of one of its octants if everything is there.
            const auto& entries{_rootNode->Entries};
            const int octant{entries.empty() ? 0 : GetOctant(*_rootNode, entries.front().Bounds.GetCenter())};
            if (!std::ranges::all_of(entries, [this, octant](const OC::Entry& entry) {
                    return GetMaxExtent(entry.Bounds) <= _rootNode->HalfWidth * 0.5f && IsCenterInCell(*_rootNode, entry.Bounds.GetCenter()) &&
                           GetOctant(*_rootNode, entry.Bounds.GetCenter()) == octant;
                })) {
                return;
            }
            _rootNode->Center = GetOctantCenter(*_rootNode, octant);
            _rootNode->HalfWidth *= 0.5f;
        } else {
            return;
        }
    }
}

bool Octree::_fitsChild(const OC::Node& node, const Box& bounds) const {
    const float childHalfWidth{node.HalfWidth * 0.5f};
    return childHalfWidth >= _minHalfWidth && GetMaxExtent(bounds) <= childHalfWidth && IsCenterInCell(node, bounds.GetCenter());
}

OC::Node* Octree::_getOrCreateChild(OC::Node* const node, const glm::vec3& position) {
    const int octant{GetOctant(*node, position)};
    auto*& child{node->Children[static_cast<std::size_t>(octant)]};
    if (!child) {
        child = _createNode();
        child->Center = GetOctantCenter(*node, octant);
        child->HalfWidth = node->HalfWidth * 0.5f;
        child->Parent = node;
        ++node->ChildCount;
    }
    return child;
}

OC::Node* Octree::_createNode() {
    if (_freeNodes.empty()) {
        return &_nodes.emplace_back();
    }
    auto* const node{_freeNodes.back()};
    _freeNodes.pop_back();
    return node;
}

void Octree::_deleteNode(OC::Node* const node) {
    // The memory of the entries is kept for the next user.
    auto entries{std::move(node->Entries)};
    entries.clear();
    *node = OC::Node{};
    node->Entries = std::move(entries);
    _freeNodes.push_back(node);
}
