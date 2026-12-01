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
#include "Events/GameEvents.h"

#include <glm/gtc/matrix_transform.hpp>

#include <vector>

namespace {

// The storages used to propagate the transforms: finding them in the registry for each entity would take longer than
// computing its transform.
class TransformPropagation {
public:
    explicit TransformPropagation(entt::registry& registry)
        : _registry{registry},
          _relativeTransforms{registry.storage<RelativeTransform>()},
          _worldTransforms{registry.storage<WorldTransform>()},
          _relationships{registry.storage<Relationship>()},
          _meshNodes{registry.storage<MeshNode>()},
          _boundingBoxes{registry.storage<BoundingBox>()},
          _worldBoundingBoxes{registry.storage<WorldBoundingBox>()},
          _dirtyFlags{registry.storage<TransformDirtyFlag>()} {}

    // World transform of the entity's parent, or the identity for root entities.
    [[nodiscard]] Transform GetParentWorldTransform(const entt::entity entity) const {
        const auto parent{_relationships.get(entity).Parent};
        return parent != entt::null && _worldTransforms.contains(parent) ? _worldTransforms.get(parent).Value : Transform{};
    }

    // True when an ancestor will also be propagated: that propagation already reaches this entity.
    [[nodiscard]] bool HasDirtyAncestor(const entt::entity entity) const {
        auto parent{_relationships.get(entity).Parent};
        while (parent != entt::null && _relationships.contains(parent)) {
            if (_dirtyFlags.contains(parent) && _relativeTransforms.contains(parent) && _worldTransforms.contains(parent)) {
                return true;
            }
            parent = _relationships.get(parent).Parent;
        }
        return false;
    }

    // Computes the world transform of entity and of its whole subtree, given the parent's world transform.
    // The updated entities are appended to updatedEntities.
    void Propagate(const entt::entity entity, const Transform& parentWorldTransform, std::vector<entt::entity>& updatedEntities) {
        const auto worldTransform{parentWorldTransform.Cumulate(_relativeTransforms.get(entity).Value)};
        _worldTransforms.get(entity).Value = worldTransform;

        // Mesh entities are not part of the hierarchy: they share the transform of the node that owns them.
        if (_meshNodes.contains(entity)) {
            for (const auto meshEntity : _meshNodes.get(entity).Meshes) {
                // patch: GpuScene listens to the changes.
                _worldTransforms.patch(meshEntity, [&worldTransform](WorldTransform& meshTransform) { meshTransform.Value = worldTransform; });
            }
        }

        if (_boundingBoxes.contains(entity)) {
            const auto worldBox{CoordUtils::TransformBox(_boundingBoxes.get(entity).Box, worldTransform)};
            if (_worldBoundingBoxes.contains(entity)) {
                _worldBoundingBoxes.get(entity).Box = worldBox;
            } else {
                _registry.emplace<WorldBoundingBox>(entity, worldBox);
            }
        }

        updatedEntities.push_back(entity);

        for (const auto child : _relationships.get(entity).Children) {
            Propagate(child, worldTransform, updatedEntities);
        }
    }

private:
    template<typename Component>
    using Storage = entt::registry::storage_for_type<Component>;

    entt::registry& _registry;
    Storage<RelativeTransform>& _relativeTransforms;
    Storage<WorldTransform>& _worldTransforms;
    Storage<Relationship>& _relationships;
    Storage<MeshNode>& _meshNodes;
    Storage<BoundingBox>& _boundingBoxes;
    Storage<WorldBoundingBox>& _worldBoundingBoxes;
    Storage<TransformDirtyFlag>& _dirtyFlags;
};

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

void TransformSystem::Init(entt::registry& registry) const {
    TransformPropagation propagation{registry};
    std::vector<entt::entity> updatedEntities{};
    const auto relationshipEntitiesView{registry.view<RelativeTransform, Relationship, WorldTransform>()};
    for (const auto entity : relationshipEntitiesView) {
        if (registry.get<Relationship>(entity).Parent == entt::null) {
            propagation.Propagate(entity, Transform{}, updatedEntities);
        }
    }

    const auto viewEntitiesView{registry.view<WorldTransform, ViewTransform>()};
    viewEntitiesView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });
}

void TransformSystem::Update(entt::registry& registry, entt::dispatcher& eventDispatcher) {
    // Propagate only from the top-most dirty entities: each subtree is visited exactly once,
    // and every entity combines its parent's (already up to date) world transform instead of walking up to the root.
    // A view and not an owning group: the group would reorder the transforms every time a flag is set or cleared.
    const auto dirtyView{registry.view<TransformDirtyFlag, RelativeTransform, WorldTransform, Relationship>()};
    TransformPropagation propagation{registry};
    _updatedEntities.clear();
    for (const auto entity : dirtyView) {
        if (!propagation.HasDirtyAncestor(entity)) {
            propagation.Propagate(entity, propagation.GetParentWorldTransform(entity), _updatedEntities);
        }
    }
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
