#pragma once

#include "Camera/CameraFactory.h"
#include "Editor/EditorCameraFactory.h"
#include "Components/BoundingBox.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/MeshNode.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"

#include <entt/entt.hpp>

// Helpers to build small scenes.
namespace SceneTesting {

// A scene node like the ones created by ModelLoader (without meshes), marked as dirty.
inline entt::entity MakeNode(entt::registry& registry, const Transform& relativeTransform = Transform{},
                             const entt::entity parent = entt::null) {
    const auto entity{registry.create()};
    registry.emplace<RelativeTransform>(entity).Value = relativeTransform;
    registry.emplace<WorldTransform>(entity);
    registry.emplace<Relationship>(entity).Parent = parent;
    registry.emplace<TransformDirtyFlag>(entity);
    if (parent != entt::null) {
        registry.get<Relationship>(parent).Children.push_back(entity);
    }
    return entity;
}

// A node at position with a box of the given half width.
inline entt::entity MakeBoxNode(entt::registry& registry, const glm::vec3 position, const float halfWidth = 0.5f,
                                const entt::entity parent = entt::null) {
    const auto entity{MakeNode(registry, Transform{position}, parent)};
    registry.emplace<BoundingBox>(entity, Box{glm::vec3{-halfWidth}, glm::vec3{halfWidth}});
    return entity;
}

// Adds a mesh entity owned by node (it has no Mesh component: no GPU data is involved).
inline entt::entity AddMeshEntity(entt::registry& registry, const entt::entity node) {
    const auto meshEntity{registry.create()};
    registry.emplace<WorldTransform>(meshEntity);
    registry.get_or_emplace<MeshNode>(node).Meshes.push_back(meshEntity);
    return meshEntity;
}

// A 90 degrees FOV, square editor camera looking down -Z.
inline entt::entity MakeActiveEditorCamera(entt::registry& registry, const glm::vec3 position = glm::vec3{0.f},
                                           const float farPlane = 100.f) {
    const auto camera{EditorCameraFactory::CreateEditorCamera(registry, position, {.FovDegrees = 90.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = farPlane}, 1.f)};
    registry.emplace<ActiveCameraTag>(camera);
    return camera;
}

}
