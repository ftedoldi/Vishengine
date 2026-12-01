#pragma once

#include "Coordinates/Transform.h"

#include <entt/entt.hpp>

// The only place where the transforms of the entities are created and changed: a change goes unnoticed without its
// TransformDirtyFlag, and nothing else has to remember it. The world transforms follow in the next update of TransformSystem.
namespace TransformUtils {

// Gives entity a place in the scene: its transform, relative to the parent, and its links in the hierarchy.
// An entity that already has a transform keeps it, and its parent.
void AddTransform(entt::registry& registry, entt::entity entity, const Transform& relativeTransform = Transform{}, entt::entity parent = entt::null);

// The entity must have a transform.
void SetRelativeTransform(entt::registry& registry, entt::entity entity, const Transform& relativeTransform);

// Changes the relative transform so that the entity ends up at worldTransform, as long as its parent does not move.
void SetWorldTransform(entt::registry& registry, entt::entity entity, const Transform& worldTransform);

}
