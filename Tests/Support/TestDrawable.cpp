#include "TestDrawable.h"

entt::entity TestDrawable::AddInstance(entt::registry& registry, const Transform& transform) const {
    const auto entity{registry.create()};
    registry.emplace<WorldTransform>(entity).Value = transform;
    registry.emplace<::Mesh>(entity, Mesh);
    registry.emplace<::Material>(entity, Material);
    return entity;
}
