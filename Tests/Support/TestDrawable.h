#pragma once

#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"

#include <entt/entt.hpp>

// What an entity needs to be drawn, besides its transform.
struct TestDrawable {
    ::Mesh Shape{};
    ::Material Look{};

    entt::entity AddInstance(entt::registry& registry, const Transform& transform) const;
};
