#pragma once

#include <glm/glm.hpp>

struct DirectionalLight {
    glm::vec3 Diffuse{};
    glm::vec3 Specular{};
    glm::vec3 Ambient{};

    // A directional light has no real position: its shadow viewpoint is kept this far behind the active camera,
    // opposite to the light direction, so the shadow map always covers the area around the camera.
    float ShadowDistance{100.f};

    // Half the width/height (in world units) of the area covered by the shadow map, centered on the camera.
    float ShadowHalfExtent{50.f};

    // Depth range of the shadow projection, measured from the shadow viewpoint along the light direction.
    // The far plane should be at least 2 * ShadowDistance to cover as much behind the camera as in front of it.
    float ShadowNearPlane{1.f};
    float ShadowFarPlane{200.f};
};
