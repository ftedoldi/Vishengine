#pragma once

#include <entt/entt.hpp>

// The registry signals that keep an external structure consistent with the components, when that cannot wait for the turn of a
// system. They only maintain invariants: no logic belongs here.
//
// Two classes mirror the registry on the GPU and own their bindings, with the same rule:
// - MeshController: counts the Mesh components that use a mesh, to release its geometry with the last one;
// - GpuScene: mirrors the (Mesh, WorldTransform) entities.
namespace RegistryBindings {

// The entities in the octree (a resource of the registry) leave it as soon as they lose their OctreeLocation, and the ones that
// may have to be inserted are collected in the SpatialCandidates. Connecting twice is the same as once.
void ConnectOctree(entt::registry& registry);

}
