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

namespace {

// World transform of the entity's parent, or the identity for root entities.
Transform GetParentWorldTransform(const entt::entity entity, const entt::registry& registry) {
    if (const auto* const relationship{registry.try_get<Relationship>(entity)}; relationship && relationship->Parent != entt::null) {
        if (const auto* const parentWorldTransform{registry.try_get<WorldTransform>(relationship->Parent)}) {
            return parentWorldTransform->Value;
        }
    }
    return Transform{};
}

// True when an ancestor is also dirty: that ancestor's propagation already reaches this entity.
template<typename DirtyGroup>
bool HasDirtyAncestor(const entt::entity entity, const DirtyGroup& dirtyGroup, const entt::registry& registry) {
    auto parent{registry.get<Relationship>(entity).Parent};
    while (parent != entt::null) {
        if (dirtyGroup.contains(parent)) {
            return true;
        }
        const auto* const parentRelationship{registry.try_get<Relationship>(parent)};
        parent = parentRelationship ? parentRelationship->Parent : entt::null;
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

void TransformSystem::Init(entt::registry& registry) const {
    const auto relationshipEntitiesView{registry.view<RelativeTransform, Relationship, WorldTransform>()};
    for (const auto entity : relationshipEntitiesView) {
        if (registry.get<Relationship>(entity).Parent == entt::null) {
            _propagateTransform(entity, Transform{}, registry, nullptr);
        }
    }

    const auto viewEntitiesView{registry.view<WorldTransform, ViewTransform>()};
    viewEntitiesView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });
}

void TransformSystem::Update(entt::registry& registry, entt::dispatcher& eventDispatcher) const {
    // Propagate only from the top-most dirty entities: each subtree is visited exactly once,
    // and every entity combines its parent's (already up to date) world transform instead of walking up to the root.
    const auto dirtyGroup{registry.group<RelativeTransform, TransformDirtyFlag>(entt::get<WorldTransform, Relationship>)};
    for (const auto entity: dirtyGroup) {
        if (!HasDirtyAncestor(entity, dirtyGroup, registry)) {
            _propagateTransform(entity, GetParentWorldTransform(entity, registry), registry, &eventDispatcher);
        }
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

void TransformSystem::_propagateTransform(const entt::entity entity,
                                          const Transform& parentWorldTransform,
                                          entt::registry& registry,
                                          entt::dispatcher* const eventDispatcher) const {
    const auto worldTransform{parentWorldTransform.Cumulate(registry.get<RelativeTransform>(entity).Value)};
    registry.get<WorldTransform>(entity).Value = worldTransform;

    // Mesh entities are not part of the hierarchy: they share the transform of the node that owns them.
    if (const auto* const meshNode{registry.try_get<MeshNode>(entity)}) {
        for (const auto meshEntity : meshNode->Meshes) {
            registry.get<WorldTransform>(meshEntity).Value = worldTransform;
        }
    }

    if (registry.all_of<BoundingBox>(entity)) {
        registry.emplace_or_replace<WorldBoundingBox>(entity, CoordUtils::ComputeWorldSpaceBox(entity, registry));
    }

    if (eventDispatcher) {
        eventDispatcher->trigger<GameEvents::TransformUpdated>({entity});
    }

    for (const auto child : registry.get<Relationship>(entity).Children) {
        _propagateTransform(child, worldTransform, registry, eventDispatcher);
    }
}
