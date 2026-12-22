#pragma once

#include <glm/glm.hpp>

/**
 * \brief A light that shines in every direction from the position of its entity.
 */
struct PointLight {
    glm::vec3 Diffuse{};
    glm::vec3 Specular{};
    glm::vec3 Ambient{};

    /**
     * \brief How the light fades, with Linear and Quadratic: at a distance d it is divided by Constant + Linear * d +
     *  Quadratic * d * d.
     */
    float Constant{1.f};
    float Linear{0.09f};
    float Quadratic{0.032f};
};
