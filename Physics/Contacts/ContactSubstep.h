#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

/**
 * \brief What the contacts read and write of the particles of a solver, as in ParticleArrays. It is a view, passed by
 *  value.
 */
struct ContactParticles {
    std::span<glm::vec3> Positions{};

    std::span<glm::vec3> Corrections{};

    std::span<const glm::vec3> Velocities{};

    std::span<const float> InverseMasses{};

    std::span<const float> Radii{};

    std::span<const float> SelfDistances{};
};

/**
 * \brief What the contacts of a substep are solved with.
 */
struct ContactSubstep {
    ContactParticles Particles{};

    /**
     * \brief The time that passes in the substep, in seconds.
     */
    float Seconds{};

    /**
     * \brief See ParticleSolverSettings::Friction.
     */
    float Friction{};

    /**
     * \brief How far leaving an old overlap may take a particle, counted as its motion, in meters.
     */
    float LeavingTravel{};

    /**
     * \brief Tells how far a particle went by its motion: not what took it out of an overlap.
     * \param particle The index of the particle.
     * \return How far it went in the substep, in meters.
     */
    [[nodiscard]] glm::vec3 MotionOf(uint32_t particle) const;

    /**
     * \brief Moves a particle, unless it is fixed.
     * \param particle The index of the particle.
     * \param offset How far it goes, in meters.
     * \param motionShare How much of it is a part of its motion, from 0 to 1. The rest takes it out of an overlap.
     */
    void Move(uint32_t particle, glm::vec3 offset, float motionShare = 1.f) const;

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
     * \brief Slower impacts do not bounce, so that what rests on the floor stays. In meters per second.
     */
    float RestingSpeed{};

    /**
     * \brief Finds how fast the two sides of a contact have to go apart.
     * \param speedBefore How fast they were going apart before the contact pushed them, in meters per second. Less than 0
     *  when they were getting closer.
     * \return The speed along the normal of the contact, in meters per second.
     */
    [[nodiscard]] float FindSpeedAfter(float speedBefore) const;
};
