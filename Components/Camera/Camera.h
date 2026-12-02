#pragma once

#include <glm/glm.hpp>

enum class CameraType {
    Perspective,
    Orthographic,
};

// The settings of a camera. Where it looks is in its transform (-Z is forward); what is computed from them is in
// Projection.
struct Camera {
    CameraType Type{CameraType::Perspective};

    // Vertical.
    float FovDegrees{};
    float NearPlaneZDistance{};
    float FarPlaneZDistance{};

    [[nodiscard]] glm::mat4 GetProjectionMatrix(float aspectRatio) const;
};
