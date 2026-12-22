#include "RegistryBindings.h"

#include "Components/BoundingBox.h"
#include "Components/OctreeLocation.h"
#include "Components/Transforms/WorldTransform.h"
#include "DataStructures/Octree.h"
#include "Resources/SpatialCandidates.h"

namespace {

void RemoveFromOctree(entt::registry& registry, const entt::entity entity) {
    if (auto* const octree{registry.ctx().find<Octree>()}) {
        octree->Remove(entity, registry);
    }
}

}

// Some classes follow the registry too, and own their bindings: MeshStore and MaterialStore (they count who uses an asset),
// GpuScene (the same entities on the GPU), PhysicsSystem and PhysicsEffectsSystem (they free the particles that go), and
// DescriptionChanges (the objects that the two make again).
void RegistryBindings::ConnectOctree(entt::registry& registry) {
    registry.on_destroy<OctreeLocation>().connect<&RemoveFromOctree>();

    auto& candidates{registry.storage<entt::reactive>(SpatialCandidates)};
    candidates.reset();
    candidates.on_construct<BoundingBox>().on_construct<WorldTransform>();
}
