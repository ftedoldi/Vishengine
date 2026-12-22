#pragma once

#include "Camera/CameraFactory.h"
#include "Components/Camera/Camera.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

namespace EditorCameraFactory {

// A camera the user flies through the scene.
entt::entity CreateEditorCamera(entt::registry& registry, glm::vec3 worldPosition, const Camera& camera, float aspectRatio);

}
