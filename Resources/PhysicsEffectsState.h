#pragma once

#include "Platform/Gpu/GpuBuffer.h"

#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief Where the particles of the physics effects are, as their last update left them, for who draws them. They stay
 *  on the GPU: the buffers are null when there are none. The EffectBody of an object says which are its own.
 */
struct PhysicsEffectsState {
    /**
     * \brief A vec4 for each particle, of which xyz is where it is after the last step, relative to Origin.
     */
    const GpuBuffer* PositionBuffer{nullptr};

    /**
     * \brief A vec4 for each particle, of which xyz is where it was before the last step, relative to Origin.
     */
    const GpuBuffer* PreviousPositionBuffer{nullptr};

    /**
     * \brief A vec4 for each particle, of which w is its radius, 0 when it does not collide.
     */
    const GpuBuffer* RadiusBuffer{nullptr};

    /**
     * \brief The distance constraints, 16 bytes each, of which the first 8 are the indices of its two particles. The
     *  free places are constraints of no length.
     */
    const GpuBuffer* ConstraintBuffer{nullptr};

    uint32_t ParticleCount{};

    uint32_t ConstraintCount{};

    /**
     * \brief How far from where it was to where it is each particle is drawn, from 0 to 1.
     */
    float Alpha{1.f};

    /**
     * \brief Where the origin of the positions is, in the world.
     */
    glm::vec3 Origin{0.f};
};
