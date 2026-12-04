#pragma once

#include <entt/entt.hpp>

// The registry signals that keep an external structure consistent with the components, when that cannot wait for the turn of a
// system. They only maintain invariants: no logic belongs here.
//
// Some classes follow the registry and own their bindings, with the same rule:
// - MeshStore and MaterialStore: count the components that use an asset, to release it with the last one;
// - GpuScene: mirrors the (Mesh, Material, WorldTransform) entities on the GPU;
// - PhysicsSystem: frees the particles of a ParticleBody that goes, and makes an object again when its description is replaced.
namespace RegistryBindings {

// The entities in the octree (a resource of the registry) leave it as soon as they lose their OctreeLocation, and the ones that
// may have to be inserted are collected in the SpatialCandidates. Connecting twice is the same as once.
void ConnectOctree(entt::registry& registry);

}
