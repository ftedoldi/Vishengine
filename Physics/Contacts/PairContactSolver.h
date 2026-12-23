#pragma once

#include "Core/ThreadPool.h"
#include "Physics/Constraints/ConstraintConstants.h"
#include "Physics/Contacts/ColoredPairs.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Contacts/ContactSubstep.h"

#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Solves the contacts between particles in the substeps of a step.
 */
class PairContactSolver {
public:
    /**
     * \brief Makes the solver.
     * \param threadPool The threads that share the pairs, null to do everything in the calling thread. It outlives the
     *  solver.
     */
    explicit PairContactSolver(ThreadPool* threadPool = nullptr);

    /**
     * \brief Tells which particles may touch in the next substeps.
     * \param pairs The particles that may touch. They are copied.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, 0 for a fixed one.
     */
    void SetPairs(std::span<const ContactPair> pairs, std::span<const float> inverseMasses);

    /**
     * \brief Takes the particles out of each other, with friction. What touched is kept for SolveVelocities().
     * \param substep The substep. The particles have already moved in it.
     */
    void Solve(const ContactSubstep& substep);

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

    // What touched in the last substep, of a color.
    struct ColorContacts {
        // For each chunk of pairs.
        std::span<const std::vector<Contact>> Chunks{};

        // Where Chunks is.
        std::vector<std::vector<Contact>> Memory{};
    };

    static void _solvePairs(const ContactSubstep& substep, std::span<const ContactPair> pairs, std::vector<Contact>& contacts);

    // A distance constraint that only pushes, with friction. The normal goes from the second to the first.
    static void _pushApart(const ContactSubstep& substep, const ContactPair& pair, glm::vec3 normal, float depth, std::vector<Contact>& contacts);

    static void _bounce(std::span<const Contact> contacts, std::span<glm::vec3> velocities, std::span<const float> inverseMasses, ContactBounce bounce);

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    ColoredPairs _pairs{};

    std::array<ColorContacts, VE::Constraint::ColorCount> _contacts{};
};
