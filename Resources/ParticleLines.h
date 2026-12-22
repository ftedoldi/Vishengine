#pragma once

#include "Platform/Gpu/GpuBuffer.h"

#include <glm/vec3.hpp>

#include <cstdint>

// The debug lines of the particles that are in buffers of the GPU, drawn from there in the views with the DebugLines layer: a line along
// each distance constraint, a cross on each particle that collides. Written by PhysicsSystem at every update; read by DebugPassSystem.
struct ParticleLines {
    // For each particle a vec4 whose xyz is where it is after the last step, one for where it was before (it is drawn Alpha of the way
    // from that to this), and one whose w is its radius, 0 if it does not collide. Null when there are none.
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
