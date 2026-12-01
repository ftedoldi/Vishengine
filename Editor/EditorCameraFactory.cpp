#include "EditorCameraFactory.h"

#include "Editor/Components/EditorCameraTag.h"
#include "Editor/Components/FlySpeed.h"

entt::entity EditorCameraFactory::CreateEditorCamera(entt::registry& registry,
                                                     const glm::vec3 worldPosition,
                                                     const float fov,
                                                     const float aspectRatio,
                                                     const float nearPlaneZDistance,
                                                     const float farPlaneZDistance,
                                                     const CameraType cameraType) {
    const auto camera{CameraFactory::CreateCamera(registry, worldPosition, fov, aspectRatio, nearPlaneZDistance, farPlaneZDistance, cameraType)};
    registry.emplace<EditorCameraTag>(camera);
    registry.emplace<FlySpeed>(camera);
    return camera;
}
