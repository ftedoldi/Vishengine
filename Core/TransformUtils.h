#pragma once

#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Coordinates/Transform.h"

#include <entt/entt.hpp>

#include <concepts>
#include <ranges>

/**
 * \brief The only way to give an entity a transform and to change it. The world transforms follow in the next update
 *  of the transforms.
 */
namespace TransformUtils {

/**
 * \brief Gives an entity a place in the scene. An entity that already has a transform keeps it, and its parent.
 * \param registry The registry of the scene.
 * \param entity The entity to place.
 * \param relativeTransform The transform of the entity, relative to its parent.
 * \param parent The parent of the entity, null for none.
 */
void AddTransform(entt::registry& registry, entt::entity entity, const Transform& relativeTransform = Transform{}, entt::entity parent = entt::null);

/**
 * \brief Puts an entity under another one in the hierarchy. Its transform is then relative to the new parent, and so it
 *  moves in the world.
 * \param registry The registry of the scene.
 * \param entity The entity to put there. One without a transform gets one at the origin.
 * \param parent The new parent, null for none. One without a transform gets one at the origin.
 * \return False when the parent is the entity itself, or is under it: nothing changes.
 */
[[nodiscard]] bool SetParent(entt::registry& registry, entt::entity entity, entt::entity parent);

#pragma region Relative transforms

/**
 * \brief Moves an entity with respect to its parent.
 * \param registry The registry of the scene.
 * \param entity An entity that has a transform.
 * \param relativeTransform The new transform, relative to the parent.
 */
void SetRelativeTransform(entt::registry& registry, entt::entity entity, const Transform& relativeTransform);

/**
 * \brief Moves many entities with respect to their parents. Much faster than one by one.
 * \tparam Entities A range of entities.
 * \tparam RelativeTransformOf A callable that takes an entity and returns its transform.
 * \param registry The registry of the scene.
 * \param entities Entities that have a transform. A view of the entities whose transform changed is not accepted.
 * \param relativeTransformOf Gives the new transform of an entity, relative to its parent.
 */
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

/**
 * \brief Finds where an entity is in the world now, also when its world transform is not up to date yet. For a few
 *  entities: reading the world transform is faster.
 * \param registry The registry of the scene.
 * \param entity The entity to look for.
 * \return The transform of the entity in the world.
 */
[[nodiscard]] Transform ComputeWorldTransform(const entt::registry& registry, entt::entity entity);

/**
 * \brief Moves an entity to a place in the world. It stays there as long as its parent does not move.
 * \param registry The registry of the scene.
 * \param entity An entity that has a transform.
 * \param worldTransform The new transform, in the world.
 */
void SetWorldTransform(entt::registry& registry, entt::entity entity, const Transform& worldTransform);

#pragma endregion

}
