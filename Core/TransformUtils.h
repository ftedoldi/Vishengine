#pragma once

#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Coordinates/Transform.h"

#include <entt/entt.hpp>

#include <concepts>
#include <ranges>

// The only place where the transforms of the entities are created and changed: a change goes unnoticed without its
// TransformDirtyFlag, and nothing else has to remember it. The world transforms follow in the next update of TransformSystem.
namespace TransformUtils {

// Gives entity a place in the scene: its transform, relative to the parent, and its links in the hierarchy.
// An entity that already has a transform keeps it, and its parent.
void AddTransform(entt::registry& registry, entt::entity entity, const Transform& relativeTransform = Transform{}, entt::entity parent = entt::null);

#pragma region Relative transforms

// The entity must have a transform.
void SetRelativeTransform(entt::registry& registry, entt::entity entity, const Transform& relativeTransform);

// The same for many entities, e.g. all the bodies moved by a step of the physics: each gets relativeTransformOf(entity). Much faster
// than one by one, because the components are found once. The entities must have a transform; they can come from a view, as long as
// it is not a view of TransformDirtyFlag.
template<std::ranges::input_range Entities, typename RelativeTransformOf>
    requires std::convertible_to<std::ranges::range_value_t<Entities>, entt::entity> &&
             std::is_invocable_r_v<Transform, const RelativeTransformOf&, entt::entity>
void SetRelativeTransforms(entt::registry& registry, const Entities& entities, const RelativeTransformOf& relativeTransformOf) {
    auto& relativeTransforms{registry.storage<RelativeTransform>()};
    auto& dirtyFlags{registry.storage<TransformDirtyFlag>()};
    for (const entt::entity entity : entities) {
        relativeTransforms.get(entity).Value = relativeTransformOf(entity);
        if (!dirtyFlags.contains(entity)) {
            dirtyFlags.emplace(entity);
        }
    }
}

#pragma endregion

#pragma region World transforms

// The world transform of an entity, also when its WorldTransform is not up to date yet (TransformSystem has not run since it, or one of
// its ancestors, changed): cumulated from the relative transforms of the entity and of its ancestors. For a few entities: it walks up the
// hierarchy, where reading WorldTransform does not.
[[nodiscard]] Transform ComputeWorldTransform(const entt::registry& registry, entt::entity entity);

// Changes the relative transform so that the entity ends up at worldTransform, as long as its parent does not move.
void SetWorldTransform(entt::registry& registry, entt::entity entity, const Transform& worldTransform);

#pragma endregion

}
