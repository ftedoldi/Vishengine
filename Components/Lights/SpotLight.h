#pragma once

#include <glm/glm.hpp>

/**
 * \brief A light that shines in a cone. The scene is not lit by it: see PointLight and DirectionalLight.
 */
struct SpotLight {
    glm::vec3 Diffuse{};
    glm::vec3 Specular{};
    glm::vec3 Ambient{};

    glm::vec3 Direction{};

    float CutOff{};
    float SpotExponent{};
};
