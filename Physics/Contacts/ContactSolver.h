#pragma once

#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Particles/ParticleSolverSettings.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief What the contacts read and write of the particles of a solver, as in ParticleArrays. It is a view, passed by
 *  value.
 */
struct ContactParticles {
    std::span<glm::vec3> Positions{};

    std::span<glm::vec3> Corrections{};

    std::span<const glm::vec3> Velocities{};

    std::span<const float> InverseMasses{};

    std::span<const float> Radii{};

    std::span<const float> SelfDistances{};
};

/**
 * \brief Solves on the CPU the contacts of a substep: the particles are taken out of each other and of the colliders,
 *  with friction, and bounce.
 */
class ContactSolver {
public:
    /**
     * \brief Takes the particles out of each other and of the colliders, with friction. What touched is kept for
     *  SolveVelocities().
     * \param particles The particles, after they and the constraints moved them in the substep.
     * \param found What may touch during the step.
     * \param planes The planes, where they are in the substep.
     * \param solids The solids, where they are in the substep.
     * \param settings How the particles are simulated.
     * \param substepSeconds The time that passes in the substep, in seconds.
     */
    void Solve(ContactParticles particles, FoundContacts found, const MovingPlanes& planes, const MovingSolids& solids,
               const ParticleSolverSettings& settings, float substepSeconds);

    /**
     * \brief Makes the particles that touched bounce, as the restitution says. It ends a substep, after Solve().
     * \param velocities The velocities of the particles, in meters per second. They already have what moved the
     *  particles in the substep.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, 0 for a fixed one.
     * \param settings How the particles are simulated.
     * \param substepSeconds The time that passes in the substep, in seconds.
     */
    void SolveVelocities(std::span<glm::vec3> velocities, std::span<const float> inverseMasses, const ParticleSolverSettings& settings,
                         float substepSeconds);

private:
    // A contact that pushed in the current substep.
    struct TouchingContact {
        uint32_t First{};

        // StaticSide (in ContactSolver.cpp) for a plane or a solid.
        uint32_t Second{};

        // From the second to the first.
        glm::vec3 Normal{};

        // Before the push. Negative: getting closer.
        float NormalSpeedBefore{};

        // Of the static side along the normal: a plane that moves.
        float StaticSpeed{};
    };

    std::vector<TouchingContact> _touchingContacts{};
};
