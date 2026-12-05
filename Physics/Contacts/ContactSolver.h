#pragma once

#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleSolverSettings.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// The contacts of a ParticleSolver in a substep: pushes apart the pairs of the ContactFinder that overlap, and the particles
// out of the colliders, with friction; then sets the velocities by the restitution. CPU only.
class ContactSolver {
public:
    // Remembers the contacts that pushed, for SolveVelocities(). collidingParticles: the ones with a radius.
    void Solve(ParticleArrays& particles, std::span<const ContactPair> pairs, std::span<const uint32_t> collidingParticles,
               const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, float substepSeconds);

    // After the velocities of the substep are what the particles did.
    void SolveVelocities(ParticleArrays& particles, const ParticleSolverSettings& settings, float substepSeconds);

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
