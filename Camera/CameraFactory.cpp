#include "CameraFactory.h"

#include "Components/Camera/AspectRatio.h"
#include "Components/Camera/EditorCameraTag.h"
#include "Components/Camera/FlySpeed.h"
#include "Components/Camera/GameCameraTag.h"
#include "Components/Camera/ViewFrustum.h"
#include "Components/Projections.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"

entt::entity CameraFactory::CreateEditorCamera(entt::registry& registry,
                                               const glm::vec3 worldPosition,
                                               const float fov,
                                               const float aspectRatio,
                                               const float nearPlaneZDistance,
                                               const float farPlaneZDistance,
                                               const CameraType cameraType) {
    const auto editorCamera{_createCamera(registry, worldPosition, fov, aspectRatio, nearPlaneZDistance, farPlaneZDistance, cameraType)};
    registry.emplace<EditorCameraTag>(editorCamera);
    registry.emplace<FlySpeed>(editorCamera);
    return editorCamera;
}

entt::entity CameraFactory::CreateGameCamera(entt::registry& registry,
                                               const glm::vec3 worldPosition,
                                               const float fov,
                                               const float aspectRatio,
                                               const float nearPlaneZDistance,
                                               const float farPlaneZDistance,
                                               const CameraType cameraType) {
    const auto gameCamera{_createCamera(registry, worldPosition, fov, aspectRatio, nearPlaneZDistance, farPlaneZDistance, cameraType)};
    registry.emplace<GameCameraTag>(gameCamera);
    return gameCamera;
}

entt::entity CameraFactory::_createCamera(entt::registry& registry,
                                          const glm::vec3 worldPosition,
                                          const float fov,
                                          const float aspectRatio,
                                          const float nearPlaneZDistance,
                                          const float farPlaneZDistance,
                                          const CameraType cameraType) {
    const auto cameraEntity{registry.create()};

    registry.emplace<TransformDirtyFlag>(cameraEntity);
    auto& camera{registry.emplace<Camera>(cameraEntity)};
    camera.Type = cameraType;
    camera.FOV = fov;
    camera.NearPlaneZDistance = nearPlaneZDistance;
    camera.FarPlaneZDistance = farPlaneZDistance;

    registry.emplace<Relationship>(cameraEntity);
    registry.emplace<RelativeTransform>(cameraEntity).Value.Position = worldPosition;

    registry.emplace<WorldTransform>(cameraEntity);
    registry.emplace<ViewTransform>(cameraEntity);

    // Kept up to date by CameraProjectionUpdaterSystem and CameraSystem.
    registry.emplace<Projection>(cameraEntity, camera.GetProjectionMatrix(aspectRatio));
    registry.emplace<AspectRatio>(cameraEntity, aspectRatio);
    registry.emplace<ViewFrustum>(cameraEntity);

    return cameraEntity;
}