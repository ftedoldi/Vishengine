#pragma once

#include "Physics/Constraints/ConstraintConstants.h"
#include "Physics/Contacts/ColoredPairs.h"
#include "Physics/Contacts/CandidateContacts.h"
#include "Physics/Contacts/ContactSubstep.h"
#include "Threading/ThreadPool.h"

#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Two particles that were pushed apart in a substep.
 */
struct ParticleContact {
    uint32_t First{};

    uint32_t Second{};

    /**
     * \brief From the second to the first.
     */
    glm::vec3 Normal{};

    /**
     * \brief How fast they went apart before the push, along the normal, in meters per second. Less than 0 when they
     *  were getting closer.
     */
    float SpeedBefore{};
};

/**
 * \brief Solves the contacts between particles in the substeps of a step.
 */
class ParticleContactSolver {
public:
    /**
     * \brief Makes the solver.
     * \param threadPool The threads that share the pairs, null to do everything in the calling thread. It outlives the
     *  solver.
     */
    explicit ParticleContactSolver(ThreadPool* threadPool = nullptr);

    /**
     * \brief Tells which particles may touch in the next substeps.
     * \param pairs The particles that may touch. They are copied.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, 0 for a fixed one.
     */
    void SetPairs(std::span<const CandidatePair> pairs, std::span<const float> inverseMasses);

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
    // What touched in the last substep, of a color.
    struct ColorContacts {
        // For each chunk of pairs: the first ChunkCount. The others keep their memory.
        std::vector<std::vector<ParticleContact>> Chunks{};

        std::size_t ChunkCount{0};
    };

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    ColoredPairs _pairs{};

    std::array<ColorContacts, VE::Constraint::ColorCount> _contacts{};
};
