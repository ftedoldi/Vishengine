#pragma once

#include <glm/vec3.hpp>

/**
 * \brief What the CPU has to know of the air. The rest is in AtmosphereTables.
 */
namespace VE::Atmosphere {

/**
 * \brief Finds how much of the light of the sun comes to the ground through the air.
 * \param sunCosine The cosine of the angle between the sun and the vertical: 1 when it is overhead.
 * \param haze How much dust there is in the air: 1 on a clear day.
 * \return The part of each color that is left, from 0 to 1. It goes to 0 while the sun sets.
 */
[[nodiscard]] glm::vec3 FindTransmittanceToSun(float sunCosine, float haze);

}
