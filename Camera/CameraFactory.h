#pragma once

#include "Components/Camera/Camera.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

namespace CameraFactory {

#pragma region Cameras

// A camera of the game. The settings are named where it is made:
// CreateGameCamera(registry, position, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, aspectRatio).
entt::entity CreateGameCamera(entt::registry& registry, glm::vec3 worldPosition, const Camera& camera, float aspectRatio);

// A camera of no particular kind.
entt::entity CreateCamera(entt::registry& registry, glm::vec3 worldPosition, const Camera& camera, float aspectRatio);

#pragma endregion

}
