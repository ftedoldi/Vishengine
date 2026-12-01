#pragma once

#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"

enum class CameraType {
    Perspective,
    Orthographic,
};

struct Camera {
    glm::vec3 Up{0.f, 1.f, 0.f};
    glm::vec3 Front{0.f, 0.f, -1.f};

    float Speed{10.f};

    float YawAngle{};
    float PitchAngle{};

    CameraType Type{CameraType::Perspective};
    float FOV{};
    float AspectRatio{};
    float NearPlaneZDistance{};
    float FarPlaneZDistance{};

    Frustum ViewFrustum{};

    // The projection described by the fields above (FOV in degrees).
    [[nodiscard]] glm::mat4 GetProjectionMatrix() const;
};
