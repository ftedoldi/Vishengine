#pragma once

#include "DataStructures/Plane.h"
#include "Physics/Colliders/KinematicColliders.h"

#include <glm/vec3.hpp>

/**
 * \brief How a plane goes from a place to another, both in the space of the solver.
 */
template<>
struct VE::Kinematic::Traits<Plane> {
    /**
     * \brief How fast the surface of a plane goes along its normal, in meters per second: dot(Gradient, position) +
     *  Offset where a position is. When the plane turns it is not the same everywhere.
     */
    struct Velocity {
        glm::vec3 Gradient{};

        float Offset{};
    };

    /**
     * \brief Finds where a plane is on its way. It turns around the line where the two ends of the way meet.
     * \param start Where the plane starts from.
     * \param target Where the plane goes. It turns by less than a right angle.
     * \param part The part of the way that is done: 0 at the start, 1 at the target.
     * \return The plane there.
     */
    [[nodiscard]] static Plane PlaceBetween(const Plane &start, const Plane &target, float part);

    /**
     * \brief Moves a plane without turning it.
     * \param plane The plane.
     * \param offset How far it goes, in meters.
     * \return The plane there.
     */
    [[nodiscard]] static Plane Translated(const Plane &plane, glm::vec3 offset);

    /**
     * \brief Finds where a plane is as soon as it is sent somewhere: there at once when it turns by a right angle or
     *  more, because no plane is between the two.
     * \param start Where the plane is.
     * \param target Where the plane is sent.
     * \return The target when the plane is there at once, the start when it goes there during the step.
     */
    [[nodiscard]] static Plane PlaceOnMove(const Plane &start, const Plane &target);

    /**
     * \brief Tells whether a plane has nowhere to go. The two places are compared exactly.
     * \param start Where the plane starts from.
     * \param target Where the plane goes.
     * \return Whether they are the same place.
     */
    [[nodiscard]] static bool IsStill(const Plane &start, const Plane &target);

    /**
     * \brief Finds how the surface of a plane moves on its way.
     * \param start Where the plane starts from.
     * \param target Where the plane goes.
     * \param seconds How long the way takes, in seconds, more than 0.
     * \return The motion of the surface along the normal.
     */
    [[nodiscard]] static Velocity VelocityBetween(const Plane &start, const Plane &target, float seconds);
};

/**
 * \brief Planes that the particles stay above: dot(Normal, position) + Distance >= radius. One that moves throws what
 *  it meets, but does not carry what lies on it.
 */
using MovingPlanes = KinematicColliders<Plane>;
