#pragma once

#include "Physics/Colliders/Solid.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Platform/Gpu/GpuBuffer.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

/**
 * \brief The particles that are simulated on the GPU, which stay in its buffers. The buffers are null when there are
 *  none.
 */
struct GpuParticlesToDraw {
    /**
     * \brief A vec4 for each particle, of which xyz is where it is after the last step of the physics.
     */
    const GpuBuffer* PositionBuffer{nullptr};

    /**
     * \brief A vec4 for each particle, of which xyz is where it was before the last step of the physics.
     */
    const GpuBuffer* PreviousPositionBuffer{nullptr};

    /**
     * \brief A vec4 for each particle, of which w is its radius, 0 when it does not collide.
     */
    const GpuBuffer* RadiusBuffer{nullptr};

    /**
     * \brief The distance constraints, 16 bytes each, of which the first 8 are the indices of its two particles. The
     *  free places are constraints of no length.
     */
    const GpuBuffer* ConstraintBuffer{nullptr};

    uint32_t ParticleCount{};

    uint32_t ConstraintCount{};
};

/**
 * \brief What the physics simulates, as its last update left it, for who wants to show it. The spans are valid until
 *  its next update. See Docs/Debug.md.
 */
struct PhysicsState {
    /**
     * \brief The particles simulated on the CPU, relative to Origin. The ParticleBody of an object says which are its
     *  own.
     */
    std::span<const glm::vec3> Positions{};

    /**
     * \brief Where the same particles were before the last step.
     */
    std::span<const glm::vec3> PreviousPositions{};

    /**
     * \brief The radii of the same particles, 0 for the ones that do not collide.
     */
    std::span<const float> Radii{};

    /**
     * \brief The distance constraints between the same particles.
     */
    std::span<const DistanceConstraint> Constraints{};

    /**
     * \brief The solids that the particles collide with, relative to Origin. The planes are where their entities are.
     */
    std::span<const Solid> Solids{};

    /**
     * \brief The particles simulated on the GPU, relative to Origin.
     */
    GpuParticlesToDraw Gpu{};

    /**
     * \brief How far from where it was to where it is each particle is drawn, from 0 to 1.
     */
    float Alpha{1.f};

    /**
     * \brief Where the origin of the positions is, in the world.
     */
    glm::vec3 Origin{0.f};
};
