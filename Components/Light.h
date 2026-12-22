#pragma once

#include <glm/glm.hpp>

/**
 * \brief A light of which only the color is known. The scene is not lit by it: see PointLight and DirectionalLight.
 */
struct Light {
    glm::vec3 Diffuse{};
};