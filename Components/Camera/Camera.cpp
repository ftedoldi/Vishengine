#include "Camera.h"

#include "Coordinates/ProjectionUtils.h"

#include <glm/trigonometric.hpp>

#include <algorithm>

glm::mat4 Camera::GetProjectionMatrix(float aspectRatio) const {
    // Guard against degenerate values (e.g. a zero-sized viewport) that would make the projection assert.
    const float nearPlane{std::max(NearPlaneZDistance, 1e-4f)};
    const float farPlane{std::max(FarPlaneZDistance, nearPlane + 1e-3f)};
    if (Type == CameraType::Orthographic) {
        // TODO: make this thing configurable
        return ProjectionUtils::MakeOrthographic(0.f, 1.f, 0.f, 1.f, nearPlane, farPlane);
    }
    aspectRatio = aspectRatio > 0.f ? aspectRatio : 1.f;
    return ProjectionUtils::MakePerspective(glm::radians(std::clamp(FovDegrees, 1.f, 179.f)), aspectRatio, nearPlane, farPlane);
}
