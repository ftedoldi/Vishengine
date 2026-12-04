#include "MovingSolids.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cassert>
#include <cmath>

namespace {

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

#pragma region Placement

void MovingSolids::Set(const std::span<const Solid> solids) {
    _solids.assign(solids.begin(), solids.end());
    _targets = _solids;
    _motions.assign(_solids.size(), {});
}

void MovingSolids::Move(const uint32_t solid, const Solid& target) {
    assert(solid < _solids.size());
    _targets[solid] = target;
    _solids[solid].Kind = target.Kind;
    _solids[solid].HalfSize = target.HalfSize;
    _solids[solid].Shape = target.Shape;
}

void MovingSolids::Translate(const glm::vec3 offset) {
    for (auto* const solids : {&_solids, &_targets}) {
        for (auto& solid : *solids) {
            solid.Position += offset;
        }
    }
}

#pragma endregion

#pragma region Steps

void MovingSolids::BeginStep(const float deltaSeconds) {
    _starts = _solids;
    for (auto solid{0uz}; solid < _solids.size(); ++solid) {
        _motions[solid] = {.Velocity = (_targets[solid].Position - _starts[solid].Position) / deltaSeconds,
                           .AngularVelocity = TurnBetween(_starts[solid].Rotation, _targets[solid].Rotation) / deltaSeconds};
    }
}

bool MovingSolids::Advance(const float progress) {
    auto hasMoved{false};
    for (auto solid{0uz}; solid < _solids.size(); ++solid) {
        const auto& start{_starts[solid]};
        const auto& target{_targets[solid]};
        // A solid that is still stays exactly where it was put: both are assigned, not computed.
        if (start.Position != target.Position || start.Rotation != target.Rotation) {
            _solids[solid].Position = glm::mix(start.Position, target.Position, progress);
            _solids[solid].Rotation = glm::slerp(start.Rotation, target.Rotation, progress);
            hasMoved = true;
        }
    }
    return hasMoved;
}

void MovingSolids::EndStep() {
    _solids = _targets;
    _motions.assign(_solids.size(), {});
}

#pragma endregion

#pragma region Getters

std::span<const Solid> MovingSolids::Get() const {
    return _solids;
}

std::span<const Solid> MovingSolids::GetTargets() const {
    return _targets;
}

std::span<const MovingSolids::Motion> MovingSolids::GetMotions() const {
    return _motions;
}

#pragma endregion
