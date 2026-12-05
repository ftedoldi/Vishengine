#include "MovingSolids.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace {

using SolidTraits = VE::Kinematic::Traits<Solid>;

// The axis that a solid turns around to go from a rotation to another, as long as the angle it turns by: the shorter way round.
glm::vec3 TurnBetween(const glm::quat from, const glm::quat to) {
    auto turn{to * glm::conjugate(from)};
    // The two quaternions of a rotation: the one of the turn of less than half a round.
    if (turn.w < 0.f) {
        turn = -turn;
    }
    const glm::vec3 axis{turn.x, turn.y, turn.z};
    const auto sine{glm::length(axis)};
    // No turn, or one so small that its axis is only rounding.
    constexpr float noTurn{1e-7f};
    return sine > noTurn ? axis / sine * (2.f * std::atan2(sine, turn.w)) : glm::vec3{0.f};
}

}

Solid SolidTraits::PlaceBetween(const Solid& start, const Solid& target, const float part) {
    auto solid{start};
    solid.Position = glm::mix(start.Position, target.Position, part);
    solid.Rotation = glm::slerp(start.Rotation, target.Rotation, part);
    return solid;
}

Solid SolidTraits::Translated(const Solid& solid, const glm::vec3 offset) {
    auto moved{solid};
    moved.Position += offset;
    return moved;
}

Solid SolidTraits::PlaceOnMove(const Solid& start, const Solid& target) {
    // Its kind and its sizes at once, where it was.
    auto solid{target};
    solid.Position = start.Position;
    solid.Rotation = start.Rotation;
    return solid;
}

bool SolidTraits::IsStill(const Solid& start, const Solid& target) {
    return start.Position == target.Position && start.Rotation == target.Rotation;
}

SolidTraits::Motion SolidTraits::MotionBetween(const Solid& start, const Solid& target, const float seconds) {
    return {.Velocity = (target.Position - start.Position) / seconds, .AngularVelocity = TurnBetween(start.Rotation, target.Rotation) / seconds};
}
