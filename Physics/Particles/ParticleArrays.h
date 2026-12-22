#pragma once

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * \brief The particles of a solver: an element of each array for each of them. Their positions are in meters, in the
 *  space of the solver.
 */
struct ParticleArrays {
    std::vector<glm::vec3> Positions{};

    /**
     * \brief The velocity of each particle, in meters per second.
     */
    std::vector<glm::vec3> Velocities{};

    /**
     * \brief What the constraints and the contacts added to the motion of the particles in the current substep, in
     *  meters.
     */
    std::vector<glm::vec3> Corrections{};

    /**
     * \brief How much the particles move when they are pushed: 1 / their mass, in 1/kg, and 0 for a fixed particle.
     */
    std::vector<float> InverseMasses{};

    /**
     * \brief The radius of the sphere of each particle, in meters, 0 for the ones that do not collide.
     */
    std::vector<float> Radii{};

    /**
     * \brief The particles of the same group, as the ones of a rope, do not collide with each other. 0 is no group:
     *  they collide with everything.
     */
    std::vector<uint32_t> Groups{};

    /**
     * \brief Where each particle was when it was added. It only tells how far apart two of an object are when it is at
     *  rest.
     */
    std::vector<glm::vec3> RestPositions{};

    /**
     * \brief How far each particle is kept from the others of its object, in meters, 0 for the ones that are not.
     */
    std::vector<float> SelfDistances{};

    /**
     * \brief Makes room for a number of particles. The new places hold fixed particles that hold still and do not
     *  collide.
     * \param capacity How many places there are afterwards.
     */
    void Resize(std::size_t capacity);
};

/**
 * \brief A fixed particle, by its index, that goes from a position to another during a step. Both are in the space of
 *  the solver.
 */
struct FixedParticleMove {
    uint32_t Particle{};

    glm::vec3 Start{};

    glm::vec3 Target{};
};
