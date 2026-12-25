#include "ColliderSet.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace {

// Out of one collider, the points may be in another; and how far in they may be left, which is rounding.
constexpr int DepenetrationRounds{4};
constexpr float DepenetrationSlack{1e-6f};

glm::vec3 FindDepenetrationOf(const Plane& plane, const std::span<const glm::vec3> points, const glm::vec3 moved, const float radius) {
    auto deepest{0.f};
    for (const auto point : points) {
        deepest = std::min(deepest, glm::dot(plane.Normal, point + moved) + plane.Distance - radius);
    }
    return deepest < -DepenetrationSlack ? -deepest * plane.Normal : glm::vec3{0.f};
}

// Of the point that is the deepest in it.
glm::vec3 FindDepenetrationOf(const Solid& solid, const std::span<const glm::vec3> points, const glm::vec3 moved, const float radius) {
    auto deepest{0.f};
    glm::vec3 way{0.f};
    for (const auto point : points) {
        const auto [normal, distance]{FindSurfaceDistance(solid, point + moved)};
        if (distance - radius < deepest) {
            deepest = distance - radius;
            way = normal;
        }
    }
    return deepest < -DepenetrationSlack ? -deepest * way : glm::vec3{0.f};
}

}

glm::vec3 FindDepenetration(const ColliderSet& colliders, const std::span<const glm::vec3> points, const float radius) {
    glm::vec3 depenetration{0.f};
    for (int round{0}; round < DepenetrationRounds; ++round) {
        const auto before{depenetration};
        for (const auto& plane : colliders.Planes) {
            depenetration += FindDepenetrationOf(plane, points, depenetration, radius);
        }
        for (const auto& solid : colliders.Solids) {
            depenetration += FindDepenetrationOf(solid, points, depenetration, radius);
        }
        // Exact: nothing was added.
        if (depenetration == before) {
            break;
        }
    }
    return depenetration;
}
