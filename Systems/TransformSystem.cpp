#include "TransformSystem.h"

#include "Components/BoundingBox.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/MeshNode.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Components/WorldBoundingBox.h"
#include "Coordinates/CoordinateUtils.h"
#include "Coordinates/Transform.h"
#include "Core/ThreadPool.h"
#include "Resources/TransformChanges.h"

#include <algorithm>
#include <cstddef>

namespace {

// Entities updated by a single task: enough to make up for the cost of starting it.
constexpr std::size_t ChunkSize{256};

// True when an ancestor will also be propagated: that propagation already reaches the entity.
template<typename View, typename Relationships>
bool HasDirtyAncestor(const entt::entity entity, const View& dirtyView, const Relationships& relationships) {
    auto parent{relationships.get(entity).Parent};
    while (parent != entt::null && relationships.contains(parent)) {
        if (dirtyView.contains(parent)) {
            return true;
        }
        parent = relationships.get(parent).Parent;
    }
    return false;
}

}

TransformSystem::TransformSystem(ThreadPool* const threadPool) : _threadPool{threadPool} {}

template<typename Function>
void TransformSystem::_forEachChunk(const std::size_t count, const Function& function) {
    const auto chunkCount{(count + ChunkSize - 1) / ChunkSize};
    if (_chunkOutputs.size() < chunkCount) {
        _chunkOutputs.resize(chunkCount);
    }
    const auto runChunk{[this, &function](const std::size_t begin, const std::size_t end) { function(begin, end, _chunkOutputs[begin / ChunkSize]); }};
    if (_threadPool) {
        _threadPool->ParallelFor(count, ChunkSize, runChunk);
    } else {
        for (std::size_t begin{0}; begin < count; begin += ChunkSize) {
            runChunk(begin, std::min(begin + ChunkSize, count));
        }
    }
    for (std::size_t chunk{0}; chunk < chunkCount; ++chunk) {
        auto& entities{_chunkOutputs[chunk].Entities};
        _updatedEntities.insert(_updatedEntities.end(), entities.begin(), entities.end());
        entities.clear();
    }
}

void TransformSystem::_propagate(entt::registry& registry) {
    // Found once: looking them up in the registry for each entity would take longer than computing its transform.
    const auto& relativeTransforms{registry.storage<RelativeTransform>()};
    auto& worldTransforms{registry.storage<WorldTransform>()};
    const auto& relationships{registry.storage<Relationship>()};
    const auto& meshNodes{registry.storage<MeshNode>()};
    const auto& boundingBoxes{registry.storage<BoundingBox>()};
    auto& worldBoundingBoxes{registry.storage<WorldBoundingBox>()};

    // One level of the hierarchy at a time: the entities of a level do not depend on each other, so the threads only write
    // components of different entities, and none is added or removed.
    for (std::size_t levelBegin{0}; levelBegin < _updatedEntities.size();) {
        const auto levelEnd{_updatedEntities.size()};
        _forEachChunk(levelEnd - levelBegin, [&, levelBegin](const std::size_t begin, const std::size_t end, ChunkOutput& output) {
            for (auto i{levelBegin + begin}; i < levelBegin + end; ++i) {
                const auto entity{_updatedEntities[i]};
                const auto& [parent, children]{relationships.get(entity)};

                auto worldTransform{relativeTransforms.get(entity).Value};
                if (parent != entt::null && worldTransforms.contains(parent)) {
                    worldTransform = worldTransforms.get(parent).Value.Cumulate(worldTransform);
                }
                worldTransforms.get(entity).Value = worldTransform;

                // Mesh entities are not part of the hierarchy: they share the transform of the node that owns them.
                if (meshNodes.contains(entity)) {
                    for (const auto meshEntity : meshNodes.get(entity).Meshes) {
                        // It may have been destroyed.
                        if (worldTransforms.contains(meshEntity)) {
                            worldTransforms.get(meshEntity).Value = worldTransform;
                            output.ChangedMeshes.push_back(meshEntity);
                        }
                    }
                }

                if (boundingBoxes.contains(entity)) {
                    if (worldBoundingBoxes.contains(entity)) {
                        worldBoundingBoxes.get(entity).Box = CoordUtils::TransformBox(boundingBoxes.get(entity).Box, worldTransform);
                    } else {
                        output.WithoutWorldBoundingBox.push_back(entity);
                    }
                }

                for (const auto child : children) {
                    // It may have been destroyed, or have no transform.
                    if (relationships.contains(child) && relativeTransforms.contains(child) && worldTransforms.contains(child)) {
                        output.Entities.push_back(child);
                    }
                }
            }
        });
        levelBegin = levelEnd;
    }

    for (auto& output : _chunkOutputs) {
        for (const auto entity : output.WithoutWorldBoundingBox) {
            registry.emplace<WorldBoundingBox>(entity, CoordUtils::TransformBox(boundingBoxes.get(entity).Box, worldTransforms.get(entity).Value));
        }
        output.WithoutWorldBoundingBox.clear();
        // Only to notify the changes: GpuScene listens to them.
        for (const auto meshEntity : output.ChangedMeshes) {
            worldTransforms.patch(meshEntity);
        }
        output.ChangedMeshes.clear();
    }
}

void TransformSystem::Init(entt::registry& registry) {
    _updatedEntities.clear();
    const auto relationshipEntitiesView{registry.view<const RelativeTransform, const Relationship, const WorldTransform>()};
    for (const auto entity : relationshipEntitiesView) {
        if (relationshipEntitiesView.get<const Relationship>(entity).Parent == entt::null) {
            _updatedEntities.push_back(entity);
        }
    }
    _propagate(registry);

    const auto viewEntitiesView{registry.view<const WorldTransform, ViewTransform>(entt::exclude<DirectionalLight>)};
    viewEntitiesView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });
}

void TransformSystem::Update(entt::registry& registry) {
    // Propagate only from the top-most dirty entities: each subtree is visited exactly once.
    // A view and not an owning group: the group would reorder the transforms every time a flag is set or cleared.
    const auto dirtyView{registry.view<const TransformDirtyFlag, const RelativeTransform, const WorldTransform, const Relationship>()};
    const auto& dirtyFlags{registry.storage<TransformDirtyFlag>()};
    const auto& relationships{registry.storage<Relationship>()};
    _updatedEntities.clear();
    _forEachChunk(dirtyFlags.size(), [&](const std::size_t begin, const std::size_t end, ChunkOutput& output) {
        for (auto i{begin}; i < end; ++i) {
            const auto entity{dirtyFlags.data()[i]};
            if (dirtyView.contains(entity) && !HasDirtyAncestor(entity, dirtyView, relationships)) {
                output.Entities.push_back(entity);
            }
        }
    });
    _propagate(registry);
    auto& changedEntities{registry.ctx().emplace<TransformChanges>().Entities};
    changedEntities.insert(changedEntities.end(), _updatedEntities.begin(), _updatedEntities.end());

    // Keep ViewTransform in sync with WorldTransform for the viewpoints whose transform changed. The one of the directional lights
    // is somewhere else, see DirectionalLightSystem.
    const auto viewTransformView{registry.view<const WorldTransform, ViewTransform, const TransformDirtyFlag>(entt::exclude<DirectionalLight>)};
    viewTransformView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });

    registry.clear<TransformDirtyFlag>();
}
