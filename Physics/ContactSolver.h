#pragma once

#include "Physics/ContactPair.h"
#include "Physics/MovingPlanes.h"
#include "Physics/MovingSolids.h"
#include "Physics/ParticleArrays.h"
#include "Physics/ParticleSolverSettings.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// The contacts of a ParticleSolver in a substep: steps 2 and 4 of the ones it describes. Of the pairs that the ContactFinder found
// for the step, the ones that overlap are pushed apart, and the particles that are in a plane or in a solid are pushed out of it; the
// friction takes back what the two sides slid along each other. Then the velocities of the contacts that pushed are set along their
// normals, as the restitution says.
// Only on the CPU: the GpuParticleSolver does the same in ParticleColliders.glsl.
class ContactSolver {
public:
    // Moves the particles out of each other and out of the colliders, and remembers the contacts that pushed, for SolveVelocities().
    // collidingParticles: the ones with a radius, which the planes and the solids stop.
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

        // How fast they were going apart (negative: getting closer) before the contact pushed them.
        float NormalSpeedBefore{};

        // How fast the static side goes along the normal: a plane that moves.
        float StaticSpeed{};
    };

    std::vector<TouchingContact> _touchingContacts{};
};
