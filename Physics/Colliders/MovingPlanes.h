#pragma once

#include "DataStructures/Plane.h"
#include "Physics/Colliders/KinematicColliders.h"

#include <glm/vec3.hpp>

// How a plane is moved by the game: see KinematicShape.
template<>
struct VE::Kinematic::Traits<Plane> {
    // How fast the surface of a plane goes along its normal during a step, where a position is: dot(Gradient, position) + Offset.
    // It depends on the position when the plane turns: near the line it turns around the surface is slow, far from it fast.
    struct Motion {
        glm::vec3 Gradient{};

        float Offset{};
    };

    // A part of the way from start to target: the plane turns around the line where the two meet.
    [[nodiscard]] static Plane PlaceBetween(const Plane &start, const Plane &target, float part);

    [[nodiscard]] static Plane Translated(const Plane &plane, glm::vec3 offset);

    // Turned by more than a right angle, no plane between the two is a part of the way: it is put at target at once.
    [[nodiscard]] static Plane PlaceOnMove(const Plane &start, const Plane &target);

    [[nodiscard]] static bool IsStill(const Plane &start, const Plane &target);

    // The height of a position above the plane goes from the one above start to the one above target: the surface rises there by
    // the difference, in seconds.
    [[nodiscard]] static Motion MotionBetween(const Plane &start, const Plane &target, float seconds);
};

// Planes that the particles stay above: dot(Normal, position) + Distance >= radius. A moving plane throws what it meets
// but does not carry it.
using MovingPlanes = KinematicColliders<Plane>;
