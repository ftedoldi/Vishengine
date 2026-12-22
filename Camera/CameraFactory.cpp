#include "CameraFactory.h"

#include "Components/Camera/GameCameraTag.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/Transform.h"
#include "Core/TransformUtils.h"

#pragma region Cameras

entt::entity CameraFactory::CreateGameCamera(entt::registry& registry, const glm::vec3 worldPosition, const Camera& camera, const float aspectRatio) {
    const auto gameCamera{CreateCamera(registry, worldPosition, camera, aspectRatio)};
    registry.emplace<GameCameraTag>(gameCamera);
    return gameCamera;
}

entt::entity CameraFactory::CreateCamera(entt::registry& registry, const glm::vec3 worldPosition, const Camera& camera, const float aspectRatio) {
    const auto cameraEntity{registry.create()};

    TransformUtils::AddTransform(registry, cameraEntity, Transform{worldPosition});
    registry.emplace<Camera>(cameraEntity, camera);
    registry.emplace<ViewTransform>(cameraEntity);

    // Kept up to date by CameraProjectionSystem.
    registry.emplace<Projection>(cameraEntity, camera.GetProjectionMatrix(aspectRatio));

    return cameraEntity;
}

#pragma endregion
