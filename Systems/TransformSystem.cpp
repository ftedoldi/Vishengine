#include "TransformSystem.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/MeshNode.h"
#include "Components/Projections.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Components/WorldBoundingBox.h"
#include "Coordinates/CoordinateUtils.h"
#include "Coordinates/Transform.h"
#include "Core/ThreadPool.h"
#include "Events/GameEvents.h"

#include <glm/gtc/matrix_transform.hpp>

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

// Moves every directional light's shadow viewpoint so that it follows the active camera, and updates its projection.
// This runs every frame (not only when the light is dirty) because it depends on the camera, which moves independently.
void UpdateDirectionalLightTransforms(entt::registry& registry) {
    // TODO: maybe change with mainCameraTag or something like that
    const auto activeCameraView{registry.view<Camera, WorldTransform, ActiveCameraTag>()};
    activeCameraView.each([&registry](entt::entity, const Camera&, const WorldTransform& cameraTransform) {
        // TODO: this should be configurable
        constexpr glm::vec3 kLocalForward{0.f, 0.f, -1.f};

        const auto directionalLights{registry.view<DirectionalLight, WorldTransform, ViewTransform>()};

        directionalLights.each([&cameraTransform, kLocalForward](const DirectionalLight& directionalLight,
                                                                 WorldTransform& directionalLightTransform,
                                                                 ViewTransform& directionalLightViewTransform) {
            const auto direction{directionalLightTransform.Value.Rotation * kLocalForward};
            // Step back against the light direction so the camera sits in the middle of the light's depth range.
            directionalLightTransform.Value.Position = cameraTransform.Value.Position - direction * directionalLight.ShadowDistance;
            directionalLightViewTransform.Value = directionalLightTransform.Value.Invert();
        });
    });

    // The shadow projection only depends on the light's settings, which can be edited at any time from the inspector.
    const auto directionalLightProjections{registry.view<DirectionalLight, Projection>()};
    directionalLightProjections.each([](const DirectionalLight& directionalLight, Projection& projection) {
        const auto halfExtent{directionalLight.ShadowHalfExtent};
        projection.Matrix = glm::ortho(-halfExtent, halfExtent, -halfExtent, halfExtent,
                                       directionalLight.ShadowNearPlane, directionalLight.ShadowFarPlane);
    });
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
                        worldTransforms.get(meshEntity).Value = worldTransform;
                        output.ChangedMeshes.push_back(meshEntity);
                    }
                }

                if (boundingBoxes.contains(entity)) {
                    if (worldBoundingBoxes.contains(entity)) {
                        worldBoundingBoxes.get(entity).Box = CoordUtils::TransformBox(boundingBoxes.get(entity).Box, worldTransform);
                    } else {
                        output.WithoutWorldBoundingBox.push_back(entity);
                    }
                }

                output.Entities.insert(output.Entities.end(), children.begin(), children.end());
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
    const auto relationshipEntitiesView{registry.view<RelativeTransform, Relationship, WorldTransform>()};
    for (const auto entity : relationshipEntitiesView) {
        if (relationshipEntitiesView.get<Relationship>(entity).Parent == entt::null) {
            _updatedEntities.push_back(entity);
        }
    }
    _propagate(registry);

    const auto viewEntitiesView{registry.view<WorldTransform, ViewTransform>()};
    viewEntitiesView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });
}

void TransformSystem::Update(entt::registry& registry, entt::dispatcher& eventDispatcher) {
    // Propagate only from the top-most dirty entities: each subtree is visited exactly once.
    // A view and not an owning group: the group would reorder the transforms every time a flag is set or cleared.
    const auto dirtyView{registry.view<TransformDirtyFlag, RelativeTransform, WorldTransform, Relationship>()};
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
    if (!_updatedEntities.empty()) {
        eventDispatcher.trigger(GameEvents::TransformsUpdated{_updatedEntities});
    }

    // Keep ViewTransform in sync with WorldTransform for the viewpoints (cameras, point lights) whose transform changed.
    const auto viewTransformView{registry.view<WorldTransform, ViewTransform, TransformDirtyFlag>()};
    viewTransformView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });

    // Directional lights follow the camera, so their world and view transforms are refreshed every frame.
    UpdateDirectionalLightTransforms(registry);

    registry.clear<TransformDirtyFlag>();
}
