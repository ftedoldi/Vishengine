#pragma once

#include <entt/entt.hpp>

namespace EntityUtils {

// Destroys entity together with its whole subtree: its children (Relationship::Children) and the mesh entities owned by
// every MeshNode in it. The entity is first removed from its parent's children.
// Must not be called while iterating a view or group that may contain any of these entities: to destroy an entity during the
// frame, give it a DeadTag.
void DestroyHierarchy(entt::registry& registry, entt::entity entity);

}
