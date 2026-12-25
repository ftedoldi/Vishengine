#include "ColliderTravel.h"

#include "Math/Geometry.h"
#include "Math/Rotation.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <variant>

namespace {

// The angle that a rotation turns by, in radians: the short way around.
float FindAngle(const glm::quat from, const glm::quat to) {
    const auto turn{Math::FindRelativeRotation(from, to)};
    return 2.f * std::asin(std::min(glm::length(glm::vec3{turn.x, turn.y, turn.z}), 1.f));
}

// How far a plane comes towards a point, or goes away from it.
float FindTravelAt(const Plane& from, const Plane& to, const glm::vec3 point) {
    return std::abs(glm::dot(to.Normal, point) + to.Distance - glm::dot(from.Normal, point) - from.Distance);
}

}

void ColliderTravel::Set(const ColliderSet& starts, const ColliderSet& targets) {
    assert(starts.Planes.size() == targets.Planes.size() && starts.Solids.size() == targets.Solids.size());
    _planes.clear();
    for (auto plane{0uz}; plane < targets.Planes.size(); ++plane) {
        const auto& from{starts.Planes[plane]};
        const auto& to{targets.Planes[plane]};
        // Assigned places: a collider that is still is exactly where it was put.
        if (from.Normal != to.Normal || from.Distance != to.Distance) {
            _planes.push_back({.From = from, .To = to});
        }
    }
    _solids.clear();
    for (auto solid{0uz}; solid < targets.Solids.size(); ++solid) {
        const auto& from{starts.Solids[solid]};
        const auto& to{targets.Solids[solid]};
        if (from.Position != to.Position || from.Rotation != to.Rotation) {
            // Its center, and its furthest point around it: but a sphere that turns pushes nothing.
            const auto boundingRadius{FindBoundingRadius(to)};
            const auto turned{std::holds_alternative<SolidSphere>(to.Shape) ? 0.f : FindAngle(from.Rotation, to.Rotation) * boundingRadius};
            _solids.push_back({.From = from.Position, .To = to.Position, .BoundingRadius = boundingRadius, .Travel = glm::distance(from.Position, to.Position) + turned});
        }
    }
}

bool ColliderTravel::IsAnyMoving() const {
    return !_planes.empty() || !_solids.empty();
}

float ColliderTravel::FindNear(const glm::vec3 center, const float radius) const {
    auto travel{0.f};
    for (const auto& [from, to] : _planes) {
        // At the center, and the rest by how the plane turns.
        travel = std::max(travel, FindTravelAt(from, to, center) + radius * glm::distance(from.Normal, to.Normal));
    }
    for (const auto& solid : _solids) {
        if (Math::FindDistanceToSegment(center, solid.From, solid.To) <= radius + solid.BoundingRadius) {
            travel = std::max(travel, solid.Travel);
        }
    }
    return travel;
}

float ColliderTravel::FindFurthest() const {
    auto travel{0.f};
    for (const auto& [from, to] : _planes) {
        // At the point of the plane that is the nearest to the origin.
        travel = std::max(travel, FindTravelAt(from, to, -from.Distance * from.Normal));
    }
    for (const auto& solid : _solids) {
        travel = std::max(travel, solid.Travel);
    }
    return travel;
}
