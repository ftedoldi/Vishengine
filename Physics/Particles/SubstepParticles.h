#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

/**
 * \brief What the constraints and the contacts read and write of the particles of a solver, as in ParticleArrays. It is
 *  a view, passed by value.
 */
struct SubstepParticles {
    std::span<glm::vec3> Positions{};

    std::span<glm::vec3> Corrections{};

    std::span<const glm::vec3> Velocities{};

    std::span<const float> InverseMasses{};

    std::span<const float> Radii{};

    std::span<const float> SelfDistances{};

    /**
     * \brief Moves a particle, unless it is fixed. A fixed one can be given by several threads at once.
     * \param particle The index of the particle.
     * \param offset How far it goes, in meters.
     * \param motionShare How much of it is a part of its motion, from 0 to 1. The rest takes it out of an overlap.
     */
    void Move(uint32_t particle, glm::vec3 offset, float motionShare = 1.f) const;
};
