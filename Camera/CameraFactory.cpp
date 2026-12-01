#include "CameraFactory.h"

#include "Components/Camera/AspectRatio.h"
#include "Components/Camera/GameCameraTag.h"
#include "Components/Camera/ViewFrustum.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Core/TransformUtils.h"

entt::entity CameraFactory::CreateGameCamera(entt::registry& registry,
                                               const glm::vec3 worldPosition,
                                               const float fov,
                                               const float aspectRatio,
                                               const float nearPlaneZDistance,
                                               const float farPlaneZDistance,
                                               const CameraType cameraType) {
    const auto gameCamera{CreateCamera(registry, worldPosition, fov, aspectRatio, nearPlaneZDistance, farPlaneZDistance, cameraType)};
    registry.emplace<GameCameraTag>(gameCamera);
    return gameCamera;
}

entt::entity CameraFactory::CreateCamera(entt::registry& registry,
                                          const glm::vec3 worldPosition,
                                          const float fov,
                                          const float aspectRatio,
                                          const float nearPlaneZDistance,
                                          const float farPlaneZDistance,
                                          const CameraType cameraType) {
    const auto cameraEntity{registry.create()};

    TransformUtils::AddTransform(registry, cameraEntity, Transform{worldPosition});
    auto& camera{registry.emplace<Camera>(cameraEntity)};
    camera.Type = cameraType;
    camera.FOV = fov;
    camera.NearPlaneZDistance = nearPlaneZDistance;
    camera.FarPlaneZDistance = farPlaneZDistance;

    registry.emplace<ViewTransform>(cameraEntity);

    // Kept up to date by CameraProjectionUpdaterSystem and CameraSystem.
    registry.emplace<Projection>(cameraEntity, camera.GetProjectionMatrix(aspectRatio));
    registry.emplace<AspectRatio>(cameraEntity, aspectRatio);
    registry.emplace<ViewFrustum>(cameraEntity);

    return cameraEntity;
}