#pragma once

#include <entt/entt.hpp>

// Keeps the octree in sync with the scene. (The destroyed entities leave it right away, see RegistryBindings.)
// reads: BoundingBox, WorldTransform, WorldBoundingBox, TransformChanges (resource)
// writes: OctreeLocation, Octree (resource), SpatialCandidates (emptied)
namespace SpatialSystem {

// Creates the octree, if needed, and inserts the whole scene. The world transforms must be up to date.
void Init(entt::registry& registry);

void Update(entt::registry& registry);

}
