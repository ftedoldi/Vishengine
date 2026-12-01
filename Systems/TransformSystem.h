#pragma once

#include "Coordinates/Transform.h"

#include "entt/entt.hpp"

#include <vector>

class TransformSystem {
public:
    void Init(entt::registry& registry) const;

    void Update(entt::registry& registry, entt::dispatcher& eventDispatcher);

private:
    // Entities updated in the current frame. Kept from frame to frame to avoid allocations.
    std::vector<entt::entity> _updatedEntities{};
};

