#pragma once

#include "Physics/Particles/SubstepParticles.h"

#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief What the contacts of a substep are solved with.
 */
struct ContactSubstep {
    SubstepParticles Particles{};

    /**
     * \brief The time that passes in the substep, in seconds.
     */
    float Seconds{};

    /**
     * \brief See ParticleSolverSettings::Friction.
     */
    float Friction{};

    /**
     * \brief The most that the depenetration from an old overlap may add to the motion of a particle, in meters.
     */
    float MaxDepenetrationMotion{};

    /**
     * \brief Tells how far a particle went by its motion: not what took it out of an overlap.
     * \param particle The index of the particle.
     * \return How far it went in the substep, in meters.
     */
    [[nodiscard]] glm::vec3 MotionOf(uint32_t particle) const;

    /**
     * \brief Finds how much of the slide of a contact the friction undoes.
     * \param slide What the two sides slid along each other in the substep, in meters.
     * \param depth How deep one side is in the other, in meters.
     * \return All of the slide, or as much of it as the friction holds.
     */
    [[nodiscard]] glm::vec3 FindSlideTakenBack(glm::vec3 slide, float depth) const;
};

/**
 * \brief How the contacts give back the speed of an impact.
 */
struct ContactBounce {
    /**
     * \brief See ParticleSolverSettings::Restitution.
     */
    float Restitution{};

    /**
     * \brief The restitution threshold: slower impacts do not bounce, so that what rests on the floor stays. In meters per
     *  second.
     */
    float RestitutionThreshold{};

    /**
     * \brief Finds how fast the two sides of a contact have to go apart.
     * \param speedBefore How fast they were going apart before the contact pushed them, in meters per second. Less than
     *  0 when they were getting closer.
     * \return The speed along the normal of the contact, in meters per second.
     */
    [[nodiscard]] float FindSpeedAfter(float speedBefore) const;
};
