#pragma once

#include <glm/vec3.hpp>

// A block of particles that nothing links, which collide with everything: marbles, sand. Made again when replaced
// (PhysicsFactory, registry.replace()): writing into it does nothing.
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
