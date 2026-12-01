#include "Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

glm::mat4 Camera::GetProjectionMatrix() const {
    // Guard against degenerate values (e.g. a zero-sized viewport) that would make glm::perspective assert.
    const float nearPlane{std::max(NearPlaneZDistance, 1e-4f)};
    const float farPlane{std::max(FarPlaneZDistance, nearPlane + 1e-3f)};
    if (Type == CameraType::Orthographic) {
        // TODO: make this thing configurable
        return glm::ortho(0.f, 1.f, 0.f, 1.f, nearPlane, farPlane);
    }
    const float aspectRatio{AspectRatio > 0.f ? AspectRatio : 1.f};
    return glm::perspective(glm::radians(std::clamp(FOV, 1.f, 179.f)), aspectRatio, nearPlane, farPlane);
}
