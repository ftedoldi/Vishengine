#pragma once

#include "Physics/Colliders/KinematicColliders.h"
#include "Physics/Colliders/Solid.h"

#include <glm/vec3.hpp>

/**
 * \brief How a solid goes from a place to another, both in the space of the solver.
 */
template<>
struct VE::Kinematic::Traits<Solid> {
    /**
     * \brief How a solid moves: a point of it goes at Velocity + cross(AngularVelocity, point - center), in meters per
     *  second.
     */
    struct Motion {
        glm::vec3 Velocity{0.f};

        /**
         * \brief The axis that the solid turns around, as long as the angle it turns by in a second, in radians.
         */
        glm::vec3 AngularVelocity{0.f};
    };

    /**
     * \brief Finds where a solid is on its way: its center goes straight, and it turns the shorter way round.
     * \param start Where the solid starts from. It has this shape all along.
     * \param target Where the solid goes.
     * \param part The part of the way that is done: 0 at the start, 1 at the target.
     * \return The solid there.
     */
    [[nodiscard]] static Solid PlaceBetween(const Solid &start, const Solid &target, float part);

    /**
     * \brief Moves a solid without turning it.
     * \param solid The solid.
     * \param offset How far it goes, in meters.
     * \return The solid there.
     */
    [[nodiscard]] static Solid Translated(const Solid &solid, glm::vec3 offset);

    /**
     * \brief Finds what a solid is as soon as it is sent somewhere: only its position and its rotation change on the
     *  way, its shape changes at once.
     * \param start Where the solid is.
     * \param target Where the solid is sent, with its new shape.
     * \return The solid where it is, with the shape of the target.
     */
    [[nodiscard]] static Solid PlaceOnMove(const Solid &start, const Solid &target);

    /**
     * \brief Tells whether a solid has nowhere to go. The two places are compared exactly, without the shapes.
     * \param start Where the solid starts from.
     * \param target Where the solid goes.
     * \return Whether they are the same place.
     */
    [[nodiscard]] static bool IsStill(const Solid &start, const Solid &target);

    /**
     * \brief Finds how a solid moves on its way.
     * \param start Where the solid starts from.
     * \param target Where the solid goes.
     * \param seconds How long the way takes, in seconds, more than 0.
     * \return The motion of the solid.
     */
    [[nodiscard]] static Motion MotionBetween(const Solid &start, const Solid &target, float seconds);
};

/**
 * \brief Solids that the colliding particles stay out of. One that moves throws what it meets, and carries what lies
 *  on it as much as the friction holds.
 */
using MovingSolids = KinematicColliders<Solid>;
