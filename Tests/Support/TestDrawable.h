#pragma once

#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/Transforms/WorldTransform.h"

#include <entt/entt.hpp>

// What an entity needs to be drawn, besides its transform.
struct TestDrawable {
    ::Mesh Shape{};
    ::Material Look{};

    entt::entity AddInstance(entt::registry& registry, const Transform& transform) const {
        const auto entity{registry.create()};
        registry.emplace<WorldTransform>(entity).Value = transform;
        registry.emplace<::Mesh>(entity, Shape);
        registry.emplace<::Material>(entity, Look);
        return entity;
    }
};
