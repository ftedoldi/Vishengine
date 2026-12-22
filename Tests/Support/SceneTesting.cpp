#include "SceneTesting.h"

#include "DataStructures/Box.h"

namespace SceneTesting {

#pragma region Nodes

entt::entity MakeNode(entt::registry& registry, const Transform& relativeTransform, const entt::entity parent) {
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

entt::entity MakeBoxNode(entt::registry& registry, const glm::vec3 position, const float halfWidth, const entt::entity parent) {
    const auto entity{MakeNode(registry, Transform{position}, parent)};
    registry.emplace<BoundingBox>(entity, Box{glm::vec3{-halfWidth}, glm::vec3{halfWidth}});
    return entity;
}

entt::entity AddMeshEntity(entt::registry& registry, const entt::entity node) {
    const auto meshEntity{registry.create()};
    registry.emplace<WorldTransform>(meshEntity);
    registry.get_or_emplace<MeshNode>(node).Meshes.push_back(meshEntity);
    return meshEntity;
}

#pragma endregion

entt::entity MakeActiveEditorCamera(entt::registry& registry, const glm::vec3 position, const float farPlane) {
    const auto camera{EditorCameraFactory::CreateEditorCamera(registry, position, {.FovDegrees = 90.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = farPlane}, 1.f)};
    registry.emplace<ActiveCameraTag>(camera);
    return camera;
}

}
