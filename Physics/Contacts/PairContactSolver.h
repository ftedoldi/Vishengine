#pragma once

#include "Physics/Contacts/ContactPair.h"
#include "Physics/Contacts/ContactSubstep.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Solves the contacts between particles in a substep.
 */
class PairContactSolver {
public:
    /**
     * \brief Takes the particles out of each other, with friction. What touched is kept for SolveVelocities().
     * \param substep The substep. The particles have already moved in it.
     * \param pairs The particles that may touch.
     */
    void Solve(const ContactSubstep& substep, std::span<const ContactPair> pairs);

    /**
     * \brief Makes the particles that touched bounce.
     * \param velocities The velocities of the particles, in meters per second, at the end of the substep.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, 0 for a fixed one.
     * \param bounce How they bounce.
     */
    void SolveVelocities(std::span<glm::vec3> velocities, std::span<const float> inverseMasses, ContactBounce bounce) const;

private:
    // Two particles that were pushed apart.
    struct Contact {
        uint32_t First{};

        uint32_t Second{};

        // From the second to the first.
        glm::vec3 Normal{};

        // Before the push. Negative: getting closer.
        float SpeedBefore{};
    };

    // A distance constraint that only pushes, with friction. The normal goes from the second to the first.
    void _pushApart(const ContactSubstep& substep, const ContactPair& pair, glm::vec3 normal, float depth);

    std::vector<Contact> _contacts{};
};
