#include "Solid.h"

#include "Physics/Colliders/TriangleBvh.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <limits>
#include <utility>

namespace {

// From the center of a sphere every way out is as short: up, where a floor leaves room.
constexpr glm::vec3 WayOutOfACenter{0.f, 1.f, 0.f};

SurfaceDistance FindSphereDistance(const Solid& sphere, const glm::vec3 point) {
    const auto fromCenter{point - sphere.Position};
    const auto distance{glm::length(fromCenter)};
    // An assigned 0, or a length that rounding made 0: no direction either way.
    return {.WayOut = distance > 0.f ? fromCenter / distance : WayOutOfACenter, .Distance = distance - sphere.Radius};
}

SurfaceDistance FindCapsuleDistance(const Solid& capsule, const glm::vec3 point) {
    // In its space, where its axis is along Y. From the point of its axis that is the nearest: a sphere around it.
    const auto local{glm::conjugate(capsule.Rotation) * (point - capsule.Position)};
    const auto fromAxis{local - glm::vec3{0.f, glm::clamp(local.y, -capsule.HalfLength, capsule.HalfLength), 0.f}};
    const auto distance{glm::length(fromAxis)};
    // On its axis every way out across it is as short: along its X.
    return {.WayOut = capsule.Rotation * (distance > 0.f ? fromAxis / distance : glm::vec3{1.f, 0.f, 0.f}), .Distance = distance - capsule.Radius};
}

SurfaceDistance FindBoxDistance(const Solid& box, const glm::vec3 point) {
    // In its space, where its sides are along the axes. How far beyond each pair of faces the point is: negative between the two.
    const auto local{glm::conjugate(box.Rotation) * (point - box.Position)};
    const auto beyond{glm::abs(local) - box.HalfExtents};
    const auto outside{glm::max(beyond, 0.f)};
    const auto distance{glm::length(outside)};
    if (distance > 0.f) {
        // Outside: away from the point of the box that is the nearest, on a face, an edge or a corner.
        return {.WayOut = box.Rotation * (glm::sign(local) * outside / distance), .Distance = distance};
    }
    // Inside: out of the face that is the nearest.
    const auto axis{beyond.x > beyond.y ? (beyond.x > beyond.z ? 0 : 2) : (beyond.y > beyond.z ? 1 : 2)};
    glm::vec3 wayOut{0.f};
    wayOut[axis] = local[axis] < 0.f ? -1.f : 1.f;
    return {.WayOut = box.Rotation * wayOut, .Distance = beyond[axis]};
}

// Of `to`, from the plane through the point of the mesh that is the nearest to `from`, facing `from`. Nothing near when the mesh
// has no point within maxDistance of `from`.
SurfaceDistance FindMeshDistance(const Solid& mesh, const glm::vec3 from, const glm::vec3 to, const float maxDistance) {
    constexpr SurfaceDistance nothingNear{.WayOut = WayOutOfACenter, .Distance = std::numeric_limits<float>::max()};
    if (!mesh.Shape || !(mesh.Scale > 0.f)) {
        return nothingNear;
    }
    // In the space of the mesh.
    const auto found{mesh.Shape->FindClosest(glm::conjugate(mesh.Rotation) * (from - mesh.Position) / mesh.Scale, maxDistance / mesh.Scale)};
    if (!found) {
        return nothingNear;
    }
    const auto onTheMesh{mesh.Position + mesh.Rotation * (found->Point * mesh.Scale)};
    const auto away{from - onTheMesh};
    const auto distance{glm::length(away)};
    // It was on the surface: no side to tell, so the one its triangle faces.
    const auto wayOut{distance > 0.f ? away / distance : mesh.Rotation * found->Normal};
    return {.WayOut = wayOut, .Distance = glm::dot(wayOut, to - onTheMesh)};
}

}

#pragma region Shape queries

SurfaceDistance FindSurfaceDistance(const Solid& solid, const glm::vec3 point) {
    switch (solid.Kind) {
        case SolidKind::Sphere:
            return FindSphereDistance(solid, point);
        case SolidKind::Box:
            return FindBoxDistance(solid, point);
        case SolidKind::Capsule:
            return FindCapsuleDistance(solid, point);
        case SolidKind::Mesh:
            return FindMeshDistance(solid, point, point, std::numeric_limits<float>::max());
    }
    std::unreachable();
}

SurfaceDistance FindContact(const Solid& solid, const glm::vec3 from, const glm::vec3 to, const float radius) {
    if (solid.Kind == SolidKind::Mesh) {
        return FindMeshDistance(solid, from, to, glm::length(to - from) + radius);
    }
    return FindSurfaceDistance(solid, to);
}

float FindReach(const Solid& solid) {
    switch (solid.Kind) {
        case SolidKind::Sphere:
            return solid.Radius;
        case SolidKind::Box:
            return glm::length(solid.HalfExtents);
        case SolidKind::Capsule:
            return solid.Radius + solid.HalfLength;
        case SolidKind::Mesh:
            // The corner of the box of its triangles that is the furthest.
            return solid.Shape ? solid.Scale * glm::length(glm::max(glm::abs(solid.Shape->GetLower()), glm::abs(solid.Shape->GetUpper()))) : 0.f;
    }
    std::unreachable();
}

#pragma endregion
