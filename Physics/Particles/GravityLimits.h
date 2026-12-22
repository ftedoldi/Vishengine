#pragma once

#include <glm/vec3.hpp>

/**
 * \brief What the gravity does in a short time, which both solvers measure other motions with. See Docs/Physics.md.
 */
namespace VE::GravityLimits {

/**
 * \brief Finds how far leaving an old overlap may take a particle in a substep, counted as its motion.
 * \param gravity How the gravity accelerates the particles, in meters per second squared.
 * \param substepSeconds How long a substep is, in seconds.
 * \return The distance, in meters.
 */
[[nodiscard]] float FindLeavingTravel(glm::vec3 gravity, float substepSeconds);

/**
 * \brief Finds how fast an impact has to be to bounce.
 * \param gravity How the gravity accelerates the particles, in meters per second squared.
 * \param substepSeconds How long a substep is, in seconds.
 * \return The speed, in meters per second. What is slower rests.
 */
[[nodiscard]] float FindRestingSpeed(glm::vec3 gravity, float substepSeconds);

/**
 * \brief Finds how much further than its velocity says the gravity may take a particle in a step.
 * \param gravity How the gravity accelerates the particles, in meters per second squared.
 * \param stepSeconds How long the step is, in seconds.
 * \return The distance, in meters: never less than what the gravity adds.
 */
[[nodiscard]] float FindStepSlack(glm::vec3 gravity, float stepSeconds);

}
