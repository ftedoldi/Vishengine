#pragma once

#include "Components/Camera/Camera.h"

#include <entt/entt.hpp>

class CameraFactory {
public:
    static entt::entity CreateGameCamera(entt::registry& registry,
                                         glm::vec3 worldPosition,
                                         float fov,
                                         float aspectRatio,
                                         float nearPlaneZDistance,
                                         float farPlaneZDistance,
                                         CameraType cameraType);

    // A camera of no particular kind.
    static entt::entity CreateCamera(entt::registry& registry,
                                      glm::vec3 worldPosition,
                                      float fov,
                                      float aspectRatio,
                                      float nearPlaneZDistance,
                                      float farPlaneZDistance,
                                      CameraType cameraType);
};