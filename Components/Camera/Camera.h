#pragma once

#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"

class Camera {
public:
    explicit Camera(glm::vec3 up = glm::vec3{0., 1., 0.},
                    glm::vec3 front = glm::vec3{0., 0., -1.});

    glm::vec3 Up{};
    glm::vec3 Front{};

    float Speed{10.f};

    float YawAngle{};
    float PitchAngle{};

    float FOV{};
    float AspectRatio{};
    float NearPlaneZDistance{};
    float FarPlaneZDistance{};

    Frustum ViewFrustum{};

    // Perspective projection from FOV (degrees), AspectRatio and the clip planes.
    [[nodiscard]] glm::mat4 GetProjectionMatrix() const;
};