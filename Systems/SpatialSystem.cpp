#include "SpatialSystem.h"

#include "Components/BoundingBox.h"
#include "Components/OctreeLocation.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Core/ThreadPool.h"
#include "DataStructures/Octree.h"
#include "Resources/SpatialCandidates.h"
#include "Resources/TransformChanges.h"

#include <algorithm>
#include <cstddef>

namespace {

// Boxes computed by a single task: enough to make up for the cost of starting it.
constexpr std::size_t ChunkSize{1024};

}

SpatialSystem::SpatialSystem(ThreadPool* const threadPool) : _threadPool{threadPool} {}

#pragma region Update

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

    if (const auto* const changes{registry.ctx().find<const TransformChanges>()}) {
        // The boxes first, in parallel: the tree can only be changed by one thread.
        const auto& entities{changes->Entities};
        const auto& boundingBoxes{registry.storage<BoundingBox>()};
        const auto& worldTransforms{registry.storage<WorldTransform>()};
        _bounds.resize(entities.size());
        const auto computeBounds{[&](const std::size_t begin, const std::size_t end) {
            for (auto i{begin}; i < end; ++i) {
                const auto entity{entities[i]};
                // Those without a box are not in the octree, which ignores them.
                if (boundingBoxes.contains(entity) && worldTransforms.contains(entity)) {
                    _bounds[i] = CoordUtils::TransformBox(boundingBoxes.get(entity).Box, worldTransforms.get(entity).Value);
                }
            }
        }};
        if (_threadPool) {
            _threadPool->ParallelFor(entities.size(), ChunkSize, computeBounds);
        } else {
            computeBounds(0, entities.size());
        }
        octree->Update(entities, _bounds, registry);
    }

    auto& candidates{registry.storage<entt::reactive>(SpatialCandidates)};
    for (const auto entity : candidates.view<const BoundingBox, const WorldTransform>(entt::exclude<OctreeLocation>)) {
        octree->Insert(entity, registry);
    }
    candidates.clear();
}

#pragma endregion
