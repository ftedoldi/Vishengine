#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

/**
 * \brief A particle that goes straight during a step, unless something stops it.
 */
struct MovingParticle {
    glm::vec3 Position{};

    /**
     * \brief How far it goes in the step, in meters.
     */
    glm::vec3 Motion{};

    float Radius{};

    float InverseMass{};

    uint32_t Group{};
};

/**
 * \brief The candidates: the particles that may touch others during a step. The index of one of them is its place here, not in
 *  the arrays of the solver.
 */
struct CandidateParticles {
    /**
     * \brief Where each is among all the particles of the solver, from the smallest to the largest.
     */
    std::span<const uint32_t> Places{};

    /**
     * \brief Of all the particles of the solver, as the next three. See ParticleArrays.
     */
    std::span<const glm::vec3> Positions{};

    std::span<const float> Radii{};

    std::span<const float> InverseMasses{};

    std::span<const uint32_t> Groups{};

    /**
     * \brief How far each goes in the step if nothing stops it, in meters.
     */
    std::span<const glm::vec3> Motions{};

    /**
     * \brief 1 for a particle of an object that is near another object, 0 for the others.
     */
    std::span<const uint8_t> NearObjects{};

    /**
     * \brief The largest radius of the particles that collide, in meters.
     */
    float MaxRadius{};

    /**
     * \brief How much further than its motion a particle may go in the step, in meters.
     */
    float Slack{};

    /**
     * \brief Tells how many particles there are.
     * \return The number of the particles.
     */
    [[nodiscard]] uint32_t GetCount() const;

    /**
     * \brief Gives a particle.
     * \param index The index of the particle.
     * \return What it is and where it goes.
     */
    [[nodiscard]] MovingParticle Get(uint32_t index) const;

    /**
     * \brief Tells whether a particle is of an object, whose particles do not collide with each other.
     * \param index The index of the particle.
     * \return Whether it has a group.
     */
    [[nodiscard]] bool IsGrouped(uint32_t index) const;

    /**
     * \brief Tells how little a particle has to go in the step to count as still.
     * \return The distance, in meters.
     */
    [[nodiscard]] float GetStillTravel() const;
};
