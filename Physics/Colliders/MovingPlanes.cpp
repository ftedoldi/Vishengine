#include "MovingPlanes.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace {

using PlaneTraits = VE::Kinematic::Traits<Plane>;

}

Plane PlaneTraits::PlaceBetween(const Plane& start, const Plane& target, const float part) {
    const auto normal{glm::mix(start.Normal, target.Normal, part)};
    const auto length{glm::length(normal)};
    return {.Normal = normal / length, .Distance = glm::mix(start.Distance, target.Distance, part) / length};
}

Plane PlaneTraits::Translated(const Plane& plane, const glm::vec3 offset) {
    return {.Normal = plane.Normal, .Distance = plane.Distance - glm::dot(plane.Normal, offset)};
}

Plane PlaneTraits::PlaceOnMove(const Plane& start, const Plane& target) {
    return glm::dot(start.Normal, target.Normal) <= 0.f ? target : start;
}

bool PlaneTraits::IsStill(const Plane& start, const Plane& target) {
    return start.Normal == target.Normal && start.Distance == target.Distance;
}

// The height of a position above the plane goes from the one above start to the one above target: the surface rises
// there by the difference, in seconds.
PlaneTraits::Velocity PlaneTraits::VelocityBetween(const Plane& start, const Plane& target, const float seconds) {
    return {.Gradient = (start.Normal - target.Normal) / seconds, .Offset = (start.Distance - target.Distance) / seconds};
}
