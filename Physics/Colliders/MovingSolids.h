#pragma once

#include "Physics/Colliders/KinematicColliders.h"
#include "Physics/Colliders/Solid.h"

#include <glm/vec3.hpp>

// How a solid is moved by the game: see KinematicShape.
template<>
struct VE::Kinematic::Traits<Solid> {
    // How a solid moves during a step: its center, and around it (the axis it turns around, as long as the angle it turns by in a
    // second, in radians). A point of it goes at Velocity + cross(AngularVelocity, point - center).
    struct Motion {
        glm::vec3 Velocity{0.f};

        glm::vec3 AngularVelocity{0.f};
    };

    // A part of the way from start to target: its center along the line between the two, and turned the shorter way round.
    [[nodiscard]] static Solid PlaceBetween(const Solid &start, const Solid &target, float part);

    [[nodiscard]] static Solid Translated(const Solid &solid, glm::vec3 offset);

    // It becomes as large as target, and a sphere or a box as it is, at once: only where it is and how it is turned change on the way.
    [[nodiscard]] static Solid PlaceOnMove(const Solid &start, const Solid &target);

    [[nodiscard]] static bool IsStill(const Solid &start, const Solid &target);

    [[nodiscard]] static Motion MotionBetween(const Solid &start, const Solid &target, float seconds);
};

// The solids that the colliding particles of a solver stay out of. A solid that is moved throws what it meets, and carries what lies
// on it, as much as the friction holds.
using MovingSolids = KinematicColliders<Solid>;
