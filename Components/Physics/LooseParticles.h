#pragma once

#include <glm/vec3.hpp>

/**
 * \brief A block of particles around its entity that nothing links, and that collide with everything: marbles, sand.
 *  Made again when replaced (PhysicsFactory, registry.replace()): writing into it does nothing.
 */
struct LooseParticles {
    /**
     * \brief How many particles the block has along the X, the Y and the Z of the entity, at least 1.
     */
    glm::uvec3 Counts{6, 6, 6};

    /**
     * \brief The radius of each particle, in meters, more than 0.
     */
    float Radius{0.1f};

    /**
     * \brief The mass of each particle, in kilograms, more than 0.
     */
    float Mass{0.05f};

    /**
     * \brief Whether they are simulated on the GPU, for many particles that the game does not read, as debris. They
     *  then do not touch the objects that are simulated on the CPU.
     */
    bool IsOnGpu{false};
};
