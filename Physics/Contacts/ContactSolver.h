#pragma once

#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ContactPair.h"
#include "Physics/Particles/ParticleSolverSettings.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// The arrays of ParticleArrays that the contacts of a substep read and write: spans, because the contacts change the
// particles, never how many they are. A view: passed by value, as a span.
struct ContactParticles {
    std::span<glm::vec3> Positions{};

    std::span<glm::vec3> Corrections{};

    std::span<const glm::vec3> Velocities{};

    std::span<const float> InverseMasses{};

    std::span<const float> Radii{};

    std::span<const float> SelfDistances{};
};

// The contacts of a ParticleSolver in a substep: pushes apart the pairs of the ContactFinder that overlap, and the particles
// out of the colliders, with friction; then sets the velocities by the restitution. CPU only.
class ContactSolver {
public:
    // Remembers the contacts that pushed, for SolveVelocities().
    void Solve(ContactParticles particles, FoundContacts found, const MovingPlanes& planes, const MovingSolids& solids,
               const ParticleSolverSettings& settings, float substepSeconds);

    // After the velocities of the substep are what the particles did.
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
