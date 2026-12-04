#include "MovingPlanes.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cassert>

namespace {

// The plane that is a part of the way from a to b: it turns around the line where the two meet.
Plane PlaneBetween(const Plane& a, const Plane& b, const float part) {
    const auto normal{glm::mix(a.Normal, b.Normal, part)};
    const auto length{glm::length(normal)};
    return {.Normal = normal / length, .Distance = glm::mix(a.Distance, b.Distance, part) / length};
}

}

#pragma region Placement

void MovingPlanes::Set(const std::span<const Plane> planes) {
    _planes.assign(planes.begin(), planes.end());
    _targets = _planes;
}

void MovingPlanes::Move(const uint32_t plane, const Plane& target) {
    assert(plane < _planes.size());
    _targets[plane] = target;
    // Turned that much, no plane between the two is a part of the way.
    if (glm::dot(_planes[plane].Normal, target.Normal) <= 0.f) {
        _planes[plane] = target;
    }
}

void MovingPlanes::Translate(const glm::vec3 offset) {
    for (auto* const planes : {&_planes, &_targets}) {
        for (auto& [normal, distance] : *planes) {
            distance -= glm::dot(normal, offset);
        }
    }
}

#pragma endregion

#pragma region Steps

void MovingPlanes::BeginStep(const float deltaSeconds) {
    _starts = _planes;
    _speeds.resize(_planes.size());
    for (auto plane{0uz}; plane < _planes.size(); ++plane) {
        // The height of a position above the plane goes from the one above where it starts to the one above where it ends: the surface
        // rises there by the difference, in the time of the step.
        _speeds[plane] = {.Gradient = (_starts[plane].Normal - _targets[plane].Normal) / deltaSeconds,
                          .Offset = (_starts[plane].Distance - _targets[plane].Distance) / deltaSeconds};
    }
}

bool MovingPlanes::Advance(const float progress) {
    auto hasMoved{false};
    for (auto plane{0uz}; plane < _planes.size(); ++plane) {
        const auto& start{_starts[plane]};
        const auto& target{_targets[plane]};
        // A plane that is still stays exactly where it was put: both are assigned, not computed.
        if (start.Normal != target.Normal || start.Distance != target.Distance) {
            _planes[plane] = PlaneBetween(start, target, progress);
            hasMoved = true;
        }
    }
    return hasMoved;
}

void MovingPlanes::EndStep() {
    _planes = _targets;
}

#pragma endregion

#pragma region Getters

std::span<const Plane> MovingPlanes::Get() const {
    return _planes;
}

std::span<const Plane> MovingPlanes::GetTargets() const {
    return _targets;
}

std::span<const MovingPlanes::Speed> MovingPlanes::GetSpeeds() const {
    return _speeds;
}

#pragma endregion
