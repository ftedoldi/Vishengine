#include "ProjectionUtils.h"

#include <glm/gtc/matrix_transform.hpp>

// With the two distances exchanged the depth goes the other way: 1 for the nearest, 0 for the farthest.

glm::mat4 ProjectionUtils::MakePerspective(const float verticalFov, const float aspectRatio, const float nearDistance, const float farDistance) {
    return glm::perspective(verticalFov, aspectRatio, farDistance, nearDistance);
}

glm::mat4 ProjectionUtils::MakeOrthographic(const float left, const float right, const float bottom, const float top, const float nearDistance, const float farDistance) {
    return glm::ortho(left, right, bottom, top, farDistance, nearDistance);
}
