#include "ColliderSet.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace {

// Out of one collider, the points may be in another; and how far in they may be left, which is rounding.
constexpr int WayOutRounds{4};
constexpr float WayOutSlack{1e-6f};

glm::vec3 FindWayOutOf(const Plane& plane, const std::span<const glm::vec3> points, const glm::vec3 moved, const float radius) {
    auto deepest{0.f};
    for (const auto point : points) {
        deepest = std::min(deepest, glm::dot(plane.Normal, point + moved) + plane.Distance - radius);
    }
    return deepest < -WayOutSlack ? -deepest * plane.Normal : glm::vec3{0.f};
}

// The way out of the point that is the deepest in it.
glm::vec3 FindWayOutOf(const Solid& solid, const std::span<const glm::vec3> points, const glm::vec3 moved, const float radius) {
    auto deepest{0.f};
    glm::vec3 way{0.f};
    for (const auto point : points) {
        const auto [normal, distance]{FindSurfaceDistance(solid, point + moved)};
        if (distance - radius < deepest) {
            deepest = distance - radius;
            way = normal;
        }
    }
    return deepest < -WayOutSlack ? -deepest * way : glm::vec3{0.f};
}

}

glm::vec3 FindWayOut(const ColliderSet& colliders, const std::span<const glm::vec3> points, const float radius) {
    glm::vec3 wayOut{0.f};
    for (int round{0}; round < WayOutRounds; ++round) {
        const auto before{wayOut};
        for (const auto& plane : colliders.Planes) {
            wayOut += FindWayOutOf(plane, points, wayOut, radius);
        }
        for (const auto& solid : colliders.Solids) {
            wayOut += FindWayOutOf(solid, points, wayOut, radius);
        }
        // Exact: nothing was added.
        if (wayOut == before) {
            break;
        }
    }
    return wayOut;
}
