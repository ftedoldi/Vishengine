#pragma once

#include <entt/entt.hpp>

// The reactive storage of the entities that may have to be inserted in the octree: the ones that got a BoundingBox or a
// WorldTransform since the last update of SpatialSystem, which empties it. Filled as decided by RegistryBindings; destroyed entities
// leave it. It does not track the moved entities: a signal for each of them, in every frame, costs much more than TransformChanges.
//
// Accessed with registry.storage<entt::reactive>(SpatialCandidates).
inline constexpr entt::id_type SpatialCandidates{entt::hashed_string::value("SpatialCandidates")};
