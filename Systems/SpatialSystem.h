#pragma once

#include "DataStructures/Octree.h"
#include "Events/GameEvents.h"

#include <entt/entt.hpp>
#include <unordered_set>

class SpatialSystem {
public:
    SpatialSystem(Octree* octree, entt::registry& registry, entt::dispatcher& sceneDispatcher);

    ~SpatialSystem();

    SpatialSystem(const SpatialSystem&) = delete;
    SpatialSystem& operator=(const SpatialSystem&) = delete;

    void Init() const;

    void Update(entt::registry& registry);

private:
    void _onTransformUpdated(GameEvents::TransformUpdated transformUpdatedEvent);

    // Removes a destroyed entity from the octree node that stores it.
    void _onOctreeLocationDestroyed(entt::registry& registry, entt::entity entity);

    void _insertNewEntities(entt::registry& registry) const;

    void _updateOctree(entt::registry& registry) const;

    void _performFrustumCulling(entt::registry& registry) const;

    std::unordered_set<entt::entity> _entities{};

    Octree* _octree{};

    entt::registry& _registry;
};