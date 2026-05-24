#pragma once

#include "entt/entt.hpp"

class TransformSystem {
public:
    void Init(entt::registry& registry) const;

    void Update(entt::registry& registry, entt::dispatcher& eventDispatcher) const;

private:
    void _initTransform(entt::entity entity, entt::registry& registry) const;

    void _updateTransform(entt::entity entity, entt::registry& registry, entt::dispatcher& eventDispatcher) const;
};

