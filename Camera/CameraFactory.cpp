#include "CameraFactory.h"

#include "Components/Camera/GameCameraTag.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/Transform.h"
#include "Core/TransformUtils.h"

#pragma region Cameras

void CameraFactory::AddCamera(entt::registry& registry, const entt::entity entity, const Camera& camera, const float aspectRatio) {
    registry.emplace_or_replace<Camera>(entity, camera);
    static_cast<void>(registry.get_or_emplace<ViewTransform>(entity));
    // Kept up to date by CameraProjectionSystem.
    registry.emplace_or_replace<Projection>(entity, camera.GetProjectionMatrix(aspectRatio));
    TransformUtils::AddTransform(registry, entity);
}

entt::entity CameraFactory::CreateGameCamera(entt::registry& registry, const glm::vec3 worldPosition, const Camera& camera, const float aspectRatio) {
    const auto gameCamera{CreateCamera(registry, worldPosition, camera, aspectRatio)};
    registry.emplace<GameCameraTag>(gameCamera);
    return gameCamera;
}

entt::entity CameraFactory::CreateCamera(entt::registry& registry, const glm::vec3 worldPosition, const Camera& camera, const float aspectRatio) {
    const auto cameraEntity{registry.create()};

    TransformUtils::AddTransform(registry, cameraEntity, Transform{worldPosition});
    AddCamera(registry, cameraEntity, camera, aspectRatio);

    return cameraEntity;
}

#pragma endregion
