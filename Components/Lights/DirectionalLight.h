#pragma once

#include <glm/glm.hpp>

struct DirectionalLight {
    glm::vec3 Diffuse{};
    glm::vec3 Specular{};
    glm::vec3 Ambient{};

    // A directional light has no real position: its shadow viewpoint is kept this far behind the active camera,
    // opposite to the light direction, so the shadow map always covers the area around the camera.
    float ShadowDistance{100.f};
};
