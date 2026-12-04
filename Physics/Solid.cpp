#include "Solid.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <utility>

namespace {

// From the center of a sphere every way out is as short: up, where a floor leaves room.
constexpr glm::vec3 WayOutOfACenter{0.f, 1.f, 0.f};

}

SolidSurface FindSurface(const Solid& solid, const glm::vec3 point) {
    const auto fromCenter{point - solid.Position};
    if (solid.Kind == SolidKind::Sphere) {
        const auto distance{glm::length(fromCenter)};
        // An assigned 0, or a length that rounding made 0: no direction either way.
        return {.Normal = distance > 0.f ? fromCenter / distance : WayOutOfACenter, .Distance = distance - solid.HalfSize.x};
    }

    // In the space of the solid, where its sides are along the axes.
    const auto local{glm::conjugate(solid.Rotation) * fromCenter};
    if (solid.Kind == SolidKind::Capsule) {
        // From the point of its axis that is the nearest: a sphere around it.
        const auto fromAxis{local - glm::vec3{0.f, glm::clamp(local.y, -solid.HalfSize.y, solid.HalfSize.y), 0.f}};
        const auto distance{glm::length(fromAxis)};
        // On its axis every way out across it is as short: along its X.
        return {.Normal = solid.Rotation * (distance > 0.f ? fromAxis / distance : glm::vec3{1.f, 0.f, 0.f}), .Distance = distance - solid.HalfSize.x};
    }
    // How far beyond each pair of faces the point is: negative between the two.
    const auto beyond{glm::abs(local) - solid.HalfSize};
    const auto outside{glm::max(beyond, 0.f)};
    const auto distance{glm::length(outside)};
    glm::vec3 normal{0.f};
    if (distance > 0.f) {
        // Outside: away from the point of the box that is the nearest, on a face, an edge or a corner.
        normal = glm::sign(local) * outside / distance;
        return {.Normal = solid.Rotation * normal, .Distance = distance};
    }
    // Inside: out of the face that is the nearest.
    const auto axis{beyond.x > beyond.y ? (beyond.x > beyond.z ? 0 : 2) : (beyond.y > beyond.z ? 1 : 2)};
    normal[axis] = local[axis] < 0.f ? -1.f : 1.f;
    return {.Normal = solid.Rotation * normal, .Distance = beyond[axis]};
}

float FindReach(const Solid& solid) {
    switch (solid.Kind) {
        case SolidKind::Sphere:
            return solid.HalfSize.x;
        case SolidKind::Box:
            return glm::length(solid.HalfSize);
        case SolidKind::Capsule:
            return solid.HalfSize.x + solid.HalfSize.y;
    }
    std::unreachable();
}
