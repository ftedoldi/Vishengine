#include "SpatialSystem.h"

#include "Components/BoundingBox.h"
#include "Components/OctreeLocation.h"
#include "Components/Transforms/WorldTransform.h"
#include "DataStructures/Octree.h"
#include "Resources/SpatialCandidates.h"
#include "Resources/TransformChanges.h"

void SpatialSystem::Init(entt::registry& registry) {
    // The smallest cells are about 1/1000 of the scene.
    constexpr int32_t maxDepth{10};
    registry.ctx().emplace<Octree>().Init(registry, maxDepth);
}

void SpatialSystem::Update(entt::registry& registry) {
    auto* const octree{registry.ctx().find<Octree>()};
    if (!octree || !octree->GetRootNode()) {
        return;
    }

    // The entities that are not in the octree, or no longer exist, are ignored.
    if (const auto* const changes{registry.ctx().find<const TransformChanges>()}) {
        octree->Update(changes->Entities, registry);
    }

    auto& candidates{registry.storage<entt::reactive>(SpatialCandidates)};
    for (const auto entity : candidates.view<const BoundingBox, const WorldTransform>(entt::exclude<OctreeLocation>)) {
        octree->Insert(entity, registry);
    }
    candidates.clear();
}
