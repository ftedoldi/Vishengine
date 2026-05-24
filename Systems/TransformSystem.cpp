#include "TransformSystem.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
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
#include "Events/GameEvents.h"

namespace {

Transform GetOrComputeWorldTransform(const entt::entity entity, entt::registry& registry) {
    const auto relativeTransform{registry.get<RelativeTransform>(entity).Value};
    auto finalTransform{relativeTransform};

    if (registry.all_of<Relationship>(entity)) {
        if (const auto parentEntity{registry.get<Relationship>(entity).Parent}; parentEntity != entt::null) {
            const auto parentWorld{GetOrComputeWorldTransform(parentEntity, registry)};
            finalTransform = parentWorld.Cumulate(relativeTransform);
        }
    }

    return finalTransform;
}

void UpdateDirectionalLightTransforms(entt::registry& registry) {
    // TODO: maybe change with mainCameraTag or something like that
    const auto activeCameraView{registry.view<Camera, WorldTransform, ActiveCameraTag>()};
    activeCameraView.each([&registry](entt::entity, const Camera&, const WorldTransform& cameraTransform) {
        // TODO: this should be configurable
        constexpr glm::vec3 kLocalForward{0.f, 0.f, -1.f};

        const auto directionalLights{registry.view<DirectionalLight, WorldTransform, TransformDirtyFlag>()};

        directionalLights.each([&cameraTransform, kLocalForward](entt::entity, const DirectionalLight& directionalLight, WorldTransform& directionalLightTransform) {
            const auto direction{directionalLightTransform.Value.Rotation * kLocalForward};
            directionalLightTransform.Value.Position = cameraTransform.Value.Position + direction * directionalLight.ShadowDistance;
        });
    });
}

}

void TransformSystem::Init(entt::registry& registry) const {
    const auto relationshipEntitiesView{registry.view<RelativeTransform, Relationship, WorldTransform>()};
    for (const auto entity : relationshipEntitiesView) {
        if (registry.get<Relationship>(entity).Parent == entt::null) {
            _initTransform(entity, registry);
        }
    }

    const auto viewEntitiesView{registry.view<WorldTransform, ViewTransform>()};
    viewEntitiesView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });
}

void TransformSystem::Update(entt::registry& registry, entt::dispatcher& eventDispatcher) const {
    const auto dirtyGroup{registry.group<RelativeTransform, TransformDirtyFlag>(entt::get<WorldTransform, Relationship>)};
    for (const auto entity: dirtyGroup) {
        _updateTransform(entity, registry, eventDispatcher);
    }

    UpdateDirectionalLightTransforms(registry);

    // Keep ViewTransform in sync with WorldTransform for every viewpoint (cameras + lights).
    // Not gated on TransformDirtyFlag so it stays consistent when WorldTransform is mutated
    // outside the dirty-flag path (e.g. directional-light follow above).
    const auto viewTransformView{registry.view<WorldTransform, ViewTransform, TransformDirtyFlag>()};
    viewTransformView.each([](const WorldTransform& worldTransform, ViewTransform& viewTransform) {
        viewTransform.Value = worldTransform.Value.Invert();
    });

    registry.clear<TransformDirtyFlag>();
}

void TransformSystem::_initTransform(const entt::entity entity, entt::registry& registry) const {
    const auto& relationship{registry.get<Relationship>(entity)};
    registry.get<WorldTransform>(entity).Value = GetOrComputeWorldTransform(entity, registry);

    if (registry.all_of<BoundingBox>(entity)) {
        registry.emplace_or_replace<WorldBoundingBox>(entity,
            CoordUtils::ComputeWorldSpaceBox(entity, registry));
    }

    for (uint32_t i{0}; i < relationship.Size; ++i) {
        _initTransform(relationship.Children[i], registry);
    }
}

void TransformSystem::_updateTransform(const entt::entity entity, entt::registry& registry, entt::dispatcher& eventDispatcher) const {
    const auto& relationship{registry.get<Relationship>(entity)};
    const auto worldTransform{GetOrComputeWorldTransform(entity, registry)};

    // TODO: profile this shit
    if (auto* const meshNode{registry.try_get<MeshNode>(entity)}) {
        for (const auto meshEntity : meshNode->Meshes) {
            registry.get<WorldTransform>(meshEntity).Value = worldTransform;
        }
    }

    registry.get<WorldTransform>(entity).Value = worldTransform;

    if (auto* wbb{registry.try_get<WorldBoundingBox>(entity)}) {
        wbb->Box = CoordUtils::ComputeWorldSpaceBox(entity, registry);
    }

    eventDispatcher.trigger<GameEvents::TransformUpdated>({entity});

    for (uint32_t i{0}; i < relationship.Size; ++i) {
        _updateTransform(relationship.Children[i], registry, eventDispatcher);
    }
}