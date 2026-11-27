#pragma once

#include <entt/entt.hpp>

namespace EntityUtils {

// Destroys entity together with its whole subtree: its children (Relationship::Children) and the mesh entities owned by
// every MeshNode in it. The entity is first removed from its parent's children, and an EntityBeginDeletion event is
// triggered for every destroyed entity.
// Must not be called while iterating a view or group that may contain any of these entities.
void DestroyHierarchy(entt::registry& registry, entt::dispatcher& dispatcher, entt::entity entity);

}
