#pragma once

#include "DataStructures/Octree.h"
#include "Events/GameEvents.h"

#include <entt/entt.hpp>

#include <vector>

// Keeps the octree in sync with the scene.
class SpatialSystem {
public:
    SpatialSystem(Octree* octree, entt::registry& registry, entt::dispatcher& sceneDispatcher);

    ~SpatialSystem();

    SpatialSystem(const SpatialSystem&) = delete;
    SpatialSystem& operator=(const SpatialSystem&) = delete;

    void Init() const;

    void Update(entt::registry& registry);

private:
    void _onTransformsUpdated(const GameEvents::TransformsUpdated& transformsUpdatedEvent);

    // An entity may have become one that belongs in the octree.
    void _onComponentConstructed(entt::registry& registry, entt::entity entity);

    // Removes a destroyed entity from the octree.
    void _onOctreeLocationDestroyed(entt::registry& registry, entt::entity entity) const;

    // Entities whose transform changed, and entities that may have to be inserted, since the last update.
    std::vector<entt::entity> _movedEntities{};
    std::vector<entt::entity> _newEntities{};

    Octree* _octree{};

    entt::registry& _registry;

    entt::dispatcher& _dispatcher;
};
