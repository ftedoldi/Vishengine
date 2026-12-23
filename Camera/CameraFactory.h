#pragma once

#include "Components/Camera/Camera.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

namespace CameraFactory {

#pragma region Cameras

/**
 * \brief Makes an entity a camera, which looks along its -Z.
 * \param registry The registry of the scene.
 * \param entity The entity to make a camera. One without a transform gets one at the origin.
 * \param camera The settings of the camera.
 * \param aspectRatio The width of its view divided by the height. It is only for the start: it then follows the
 *  viewport that shows the camera.
 */
void AddCamera(entt::registry& registry, entt::entity entity, const Camera& camera = {}, float aspectRatio = 1.f);

/**
 * \brief Makes a camera of the game, which looks along the -Z of the world.
 * \param registry The registry of the scene.
 * \param worldPosition Where the camera is, in the world.
 * \param camera The settings of the camera, named where it is made: {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f,
 *  .FarPlaneZDistance = 300.f}.
 * \param aspectRatio The width of its view divided by the height. It is only for the start: it then follows the
 *  viewport that shows the camera.
 * \return The entity of the camera.
 */
entt::entity CreateGameCamera(entt::registry& registry, glm::vec3 worldPosition, const Camera& camera, float aspectRatio);

/**
 * \brief Makes a camera of no particular kind, which looks along the -Z of the world.
 * \param registry The registry of the scene.
 * \param worldPosition Where the camera is, in the world.
 * \param camera The settings of the camera.
 * \param aspectRatio The width of its view divided by the height. It is only for the start: it then follows the
 *  viewport that shows the camera.
 * \return The entity of the camera.
 */
entt::entity CreateCamera(entt::registry& registry, glm::vec3 worldPosition, const Camera& camera, float aspectRatio);

#pragma endregion

}
