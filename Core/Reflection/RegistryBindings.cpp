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

void RegistryBindings::ConnectOctree(entt::registry& registry) {
    registry.on_destroy<OctreeLocation>().connect<&RemoveFromOctree>();

    auto& candidates{registry.storage<entt::reactive>(SpatialCandidates)};
    candidates.reset();
    candidates.on_construct<BoundingBox>().on_construct<WorldTransform>();
}
