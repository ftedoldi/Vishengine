#pragma once

#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ColliderContactSolver.h"
#include "Physics/Contacts/CandidateContacts.h"
#include "Physics/Contacts/ParticleContactSolver.h"
#include "Physics/Particles/ParticleSolverSettings.h"
#include "Physics/Particles/SubstepParticles.h"
#include "Threading/ThreadPool.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

/**
 * \brief Solves on the CPU the contacts of a substep: the particles are taken out of each other and of the colliders,
 *  with friction, and bounce.
 */
class ContactSolver {
public:
    /**
     * \brief Makes the solver.
     * \param threadPool The threads that share the contacts, null to do everything in the calling thread. It outlives
     *  the solver.
     */
    explicit ContactSolver(ThreadPool* threadPool = nullptr);

    /**
     * \brief Tells what may touch in the next substeps.
     * \param found What was found for the step. It stays valid until the last substep.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, 0 for a fixed one.
     */
    void BeginStep(const CandidateContacts& found, std::span<const float> inverseMasses);

    /**
     * \brief Takes the particles out of each other and of the colliders, with friction. What touched is kept for
     *  SolveVelocities().
     * \param particles The particles, after they and the constraints moved them in the substep.
     * \param planes The planes, where they are in the substep.
     * \param solids The solids, where they are in the substep.
     * \param settings How the particles are simulated.
     * \param substepSeconds The time that passes in the substep, in seconds.
     */
    void Solve(SubstepParticles particles, const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, float substepSeconds);

    /**
     * \brief Makes the particles that touched bounce, as the restitution says. It ends a substep, after Solve().
     * \param velocities The velocities of the particles, in meters per second. They already have what moved the
     *  particles in the substep.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, 0 for a fixed one.
     * \param settings How the particles are simulated.
     * \param substepSeconds The time that passes in the substep, in seconds.
     */
    void SolveVelocities(std::span<glm::vec3> velocities, std::span<const float> inverseMasses, const ParticleSolverSettings& settings,
                         float substepSeconds) const;

private:
    ParticleContactSolver _pairs;

    ColliderContactSolver _colliders;

    // The ones that may touch the colliders.
    std::span<const uint32_t> _collidingParticles{};
};
