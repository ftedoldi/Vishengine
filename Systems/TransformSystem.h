#pragma once

#include "Coordinates/Transform.h"

#include "entt/entt.hpp"

class TransformSystem {
public:
    void Init(entt::registry& registry) const;

    void Update(entt::registry& registry, entt::dispatcher& eventDispatcher) const;

private:
    // Computes the world transform of entity and of its whole subtree, given the parent's world transform.
    // When eventDispatcher is set, a TransformUpdated event is triggered for every updated entity.
    void _propagateTransform(entt::entity entity,
                             const Transform& parentWorldTransform,
                             entt::registry& registry,
                             entt::dispatcher* eventDispatcher) const;
};

