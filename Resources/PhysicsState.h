#pragma once

#include "Physics/Colliders/Solid.h"
#include "Physics/Constraints/DistanceConstraint.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

/**
 * @brief The particles of the GPU solver, which stay in its buffers: OpenGL names, 0 when there are none.
 */
struct GpuParticlesToDraw {
    // A vec4 for each particle, of which xyz is where it is after the last step, and where it was before it.
    uint32_t PositionBuffer{};

    uint32_t PreviousPositionBuffer{};

    // A vec4 for each particle, of which w is its radius: 0 for the ones that do not collide.
    uint32_t RadiusBuffer{};

    // All the distance constraints, in the order of the solver: 16 bytes each, of which the first 8 are the indices of its two
    // particles. Also the free places, constraints of no length.
    uint32_t ConstraintBuffer{};

    uint32_t ParticleCount{};

    uint32_t ConstraintCount{};
};

/**
 * @brief What the physics simulates, as it left it at its last update, for who wants to show it. Written by PhysicsSystem at every
 * update. The spans are into its own arrays: valid until its next update. See Docs/Debug.md.
 */
struct PhysicsState {
    // The particles of the CPU solver, in its space. The ParticleBody of an object that is not IsOnGpu says which are its.
    std::span<const glm::vec3> Positions{};

    // Where they were before the last step: a particle is drawn Alpha of the way from here to Positions.
    std::span<const glm::vec3> PreviousPositions{};

    std::span<const float> Radii{};

    std::span<const DistanceConstraint> Constraints{};

    // The solids that the particles collide with, in the same space. The planes are where their entities are.
    std::span<const Solid> Solids{};

    // The particles of the GPU solver, in the same space. The ParticleBody of an object that is IsOnGpu says which are its.
    GpuParticlesToDraw Gpu{};

    float Alpha{1.f};

    // Where the origin of the space of the solvers is, in the world.
    glm::vec3 Origin{0.f};
};
