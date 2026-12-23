#include "EditorCameraFactory.h"

#include "Components/NotSavedTag.h"
#include "Editor/Components/EditorCameraTag.h"
#include "Editor/Components/FlySpeed.h"

entt::entity EditorCameraFactory::CreateEditorCamera(entt::registry& registry, const glm::vec3 worldPosition, const Camera& camera, const float aspectRatio) {
    const auto cameraEntity{CameraFactory::CreateCamera(registry, worldPosition, camera, aspectRatio)};
    registry.emplace<EditorCameraTag>(cameraEntity);
    registry.emplace<FlySpeed>(cameraEntity);
    registry.emplace<NotSavedTag>(cameraEntity);
    return cameraEntity;
}
