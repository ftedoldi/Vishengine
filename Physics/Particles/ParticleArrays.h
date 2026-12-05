#pragma once

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

// The particles of a ParticleSolver: an element of each array for each of them, addressed by its index. Separate arrays, because the
// steps of a substep read different ones. Plain data: the solver, the ContactFinder and the ContactSolver read and write them.
struct ParticleArrays {
    std::vector<glm::vec3> Positions{};

    std::vector<glm::vec3> Velocities{};

    // How much the constraints moved the particles in the current substep.
    std::vector<glm::vec3> Corrections{};

    // 1 / mass: how much a particle moves when pushed. 0: it does not move. What the solver uses: never divided by.
    std::vector<float> InverseMasses{};

    // Of the sphere of each particle: 0 if it does not collide.
    std::vector<float> Radii{};

    // The particles of the same group do not collide with each other (the ones of a rope); 0 is no group: they collide with everything.
    std::vector<uint32_t> Groups{};

    // Where each particle was when it was added: how far two of an object are when it is at rest. And how far from the others of
    // its object it is kept: 0 for the ones that are not.
    std::vector<glm::vec3> RestPositions{};

    std::vector<float> SelfDistances{};

    // Every array to capacity elements. The new places hold still, fixed particles.
    void Resize(std::size_t capacity);
};

// A fixed particle on its way during the current step (see ParticleSolver::MoveFixedParticle).
struct FixedParticleMove {
    uint32_t Particle{};

    glm::vec3 Start{};

    glm::vec3 Target{};
};
