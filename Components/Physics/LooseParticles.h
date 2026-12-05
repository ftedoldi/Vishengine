#pragma once

#include <glm/vec3.hpp>

// Particles that nothing links, which collide with each other and with everything: a block of marbles, of sand, of balls, made around
// its entity by PhysicsSystem, that falls and piles up. It is made again when this component is replaced (with PhysicsFactory, or
// registry.replace()): writing into it afterwards does nothing.
struct LooseParticles {
    // Along the X, Y and Z axes of the entity.
    glm::uvec3 Counts{6, 6, 6};

    // Of each particle, in meters.
    float Radius{0.1f};

    // Of each particle, in kilograms.
    float Mass{0.05f};

    // Simulated on the GPU instead of the CPU: see PhysicsSystem. For many particles that the game does not read, as debris.
    bool IsOnGpu{false};
};
