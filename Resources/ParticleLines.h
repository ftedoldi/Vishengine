#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

class GpuBuffer;

// The debug lines of the particles that are in buffers of the GPU: a line along each distance constraint, and a cross as large as
// its sphere on each particle that collides. Drawn from those buffers in the views with the DebugLines layer, without bringing the
// particles to the CPU. Written from scratch by PhysicsSystem at every update; read by DebugPassSystem.
struct ParticleLines {
    // Two buffers with a vec4 for each particle, of which xyz is where it is after the last step of the physics, and where it was before
    // it: a particle is drawn Alpha of the way from the second to the first. And one with a vec4 for each, of which w is its radius: 0 for
    // the ones that do not collide. Null when there are none.
    const GpuBuffer* PositionBuffer{nullptr};

    const GpuBuffer* PreviousPositionBuffer{nullptr};

    const GpuBuffer* RadiusBuffer{nullptr};

    // A buffer of distance constraints: 16 bytes each, of which the first 8 are the indices of its two particles.
    const GpuBuffer* ConstraintBuffer{nullptr};

    // How many of each to draw: none, when the lines are not wanted.
    uint32_t ParticleCount{};

    uint32_t ConstraintCount{};

    float Alpha{1.f};

    // Where the origin of those positions is, in the world.
    glm::vec3 Origin{0.f};

    glm::vec3 ConstraintColor{1.f};

    glm::vec3 ParticleColor{1.f};
};
