#pragma once

#include <glm/vec3.hpp>

namespace VE::Scene {

/**
 * \brief The sun of a scene, for its sky.
 */
struct SunLight {
    /**
     * \brief Where it is, of length 1.
     */
    glm::vec3 ToSun{};

    /**
     * \brief The light that a white surface sends which faces it when it is overhead, linear.
     */
    glm::vec3 Color{};
};

}
