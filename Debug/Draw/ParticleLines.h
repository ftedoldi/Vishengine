#pragma once

#include "Platform/Gpu/GpuBuffer.h"

#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief The debug lines of the particles that are simulated on the GPU, for the views that show debug lines: a line
 *  along each distance constraint, a cross on each particle that collides.
 */
struct ParticleLines {
    /**
     * \brief A vec4 for each particle, of which xyz is where it is after the last step of the physics. Null when there
     *  is nothing to draw.
     */
    const GpuBuffer* PositionBuffer{nullptr};

    /**
     * \brief A vec4 for each particle, of which xyz is where it was before the last step of the physics. Null when
     *  there is nothing to draw.
     */
    const GpuBuffer* PreviousPositionBuffer{nullptr};

    /**
     * \brief A vec4 for each particle, of which w is its radius, 0 when it does not collide. Null when there is
     *  nothing to draw.
     */
    const GpuBuffer* RadiusBuffer{nullptr};

    /**
     * \brief The distance constraints, 16 bytes each, of which the first 8 are the indices of its two particles. Null
     *  when there is nothing to draw.
     */
    const GpuBuffer* ConstraintBuffer{nullptr};

    /**
     * \brief How many particles to draw, 0 when the lines are not wanted.
     */
    uint32_t ParticleCount{};

    /**
     * \brief How many constraints to draw, 0 when the lines are not wanted.
     */
    uint32_t ConstraintCount{};

    /**
     * \brief How far from where it was to where it is each particle is drawn, from 0 to 1.
     */
    float Alpha{1.f};

    /**
     * \brief Where the origin of the positions is, in the world.
     */
    glm::vec3 Origin{0.f};

    /**
     * \brief The color of the lines along the constraints, from 0 to 1.
     */
    glm::vec3 ConstraintColor{1.f};

    /**
     * \brief The color of the crosses on the particles, from 0 to 1.
     */
    glm::vec3 ParticleColor{1.f};
};
