#pragma once

#include "Physics/Constraints/DistanceConstraint.h"

#include <glm/vec3.hpp>

#include <span>

/**
 * \brief What the physics simulates, as its last update left it, for who wants to show it. The spans are valid until
 *  its next update. See Docs/Physics.md.
 */
struct PhysicsState {
    /**
     * \brief The particles, relative to Origin. The ParticleBody of an object says which are its own.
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
     * \brief How far from where it was to where it is each particle is drawn, from 0 to 1.
     */
    float Alpha{1.f};

    /**
     * \brief Where the origin of the positions is, in the world.
     */
    glm::vec3 Origin{0.f};
};
