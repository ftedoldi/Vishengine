#pragma once

#include "Camera/CameraFactory.h"
#include "Components/Camera/Camera.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

namespace EditorCameraFactory {

/**
 * \brief Makes a camera that the user flies through the scene. It looks along the -Z of the world.
 * \param registry The registry of the scene.
 * \param worldPosition Where the camera is, in the world.
 * \param camera The settings of the camera.
 * \param aspectRatio The width of its view divided by the height. It is only for the start: it then follows the
 *  viewport that shows the camera.
 * \return The entity of the camera.
 */
entt::entity CreateEditorCamera(entt::registry& registry, glm::vec3 worldPosition, const Camera& camera, float aspectRatio);

}
