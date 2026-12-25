#include "Solid.h"

#include "Math/Geometry.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>

#include <limits>

namespace {

// At the center of a sphere every direction is as good: up, where a floor leaves room.
constexpr glm::vec3 NormalAtACenter{0.f, 1.f, 0.f};

// Of `to`, from the plane through the point of the mesh that is the nearest to `from`, facing `from`. Nothing near when the mesh
// has no point within maxDistance of `from`.
SurfaceDistance FindMeshDistance(const Solid& solid, const SolidMesh& mesh, const glm::vec3 from, const glm::vec3 to, const float maxDistance) {
    constexpr SurfaceDistance nothingNear{.Normal = NormalAtACenter, .Distance = std::numeric_limits<float>::max()};
    if (!mesh.Triangles || !glm::all(glm::greaterThanEqual(mesh.Scale, glm::vec3{0.f}))) {
        return nothingNear;
    }
    // In the space of the mesh, as large as it is.
    const auto found{mesh.Triangles->FindClosest(glm::conjugate(solid.Rotation) * (from - solid.Position), maxDistance, mesh.Scale)};
    if (!found) {
        return nothingNear;
    }
    const auto onTheMesh{solid.Position + solid.Rotation * found->Point};
    const auto away{from - onTheMesh};
    const auto distance{glm::length(away)};
    // It was on the surface: no side to tell, so the one its triangle faces.
    const auto normal{distance > 0.f ? away / distance : solid.Rotation * found->Normal};
    return {.Normal = normal, .Distance = glm::dot(normal, to - onTheMesh)};
}

#pragma region Distances of each kind

SurfaceDistance FindDistance(const Solid& solid, const SolidSphere& sphere, const glm::vec3 point) {
    const auto fromCenter{point - solid.Position};
    const auto distance{glm::length(fromCenter)};
    // An assigned 0, or a length that rounding made 0: no direction either way.
    return {.Normal = distance > 0.f ? fromCenter / distance : NormalAtACenter, .Distance = distance - sphere.Radius};
}

SurfaceDistance FindDistance(const Solid& solid, const SolidBox& box, const glm::vec3 point) {
    // In its space, where its sides are along the axes. How far beyond each pair of faces the point is: negative between the two.
    const auto local{glm::conjugate(solid.Rotation) * (point - solid.Position)};
    const auto beyond{glm::abs(local) - box.HalfExtents};
    const auto outside{glm::max(beyond, 0.f)};
    const auto distance{glm::length(outside)};
    if (distance > 0.f) {
        // Outside: away from the point of the box that is the nearest, on a face, an edge or a corner.
        return {.Normal = solid.Rotation * (glm::sign(local) * outside / distance), .Distance = distance};
    }
    // Inside: out of the face that is the nearest.
    const auto axis{Math::FindLargestComponent(beyond)};
    glm::vec3 normal{0.f};
    normal[axis] = local[axis] < 0.f ? -1.f : 1.f;
    return {.Normal = solid.Rotation * normal, .Distance = beyond[axis]};
}

SurfaceDistance FindDistance(const Solid& solid, const SolidCapsule& capsule, const glm::vec3 point) {
    // In its space, where its axis is along Y. From the point of its axis that is the nearest: a sphere around it.
    const auto local{glm::conjugate(solid.Rotation) * (point - solid.Position)};
    const auto fromAxis{local - glm::vec3{0.f, glm::clamp(local.y, -capsule.HalfLength, capsule.HalfLength), 0.f}};
    const auto distance{glm::length(fromAxis)};
    // On its axis every direction across it is as good: along its X.
    return {.Normal = solid.Rotation * (distance > 0.f ? fromAxis / distance : glm::vec3{1.f, 0.f, 0.f}), .Distance = distance - capsule.Radius};
}

SurfaceDistance FindDistance(const Solid& solid, const SolidMesh& mesh, const glm::vec3 point) {
    return FindMeshDistance(solid, mesh, point, point, std::numeric_limits<float>::max());
}

#pragma endregion

#pragma region Bounding radius of each kind

float FindShapeBoundingRadius(const SolidSphere& sphere) {
    return sphere.Radius;
}

float FindShapeBoundingRadius(const SolidBox& box) {
    return glm::length(box.HalfExtents);
}

float FindShapeBoundingRadius(const SolidCapsule& capsule) {
    return capsule.Radius + capsule.HalfLength;
}

float FindShapeBoundingRadius(const SolidMesh& mesh) {
    // The corner of the box of its triangles that is the furthest.
    return mesh.Triangles ? glm::length(mesh.Scale * glm::max(glm::abs(mesh.Triangles->GetLower()), glm::abs(mesh.Triangles->GetUpper()))) : 0.f;
}

#pragma endregion

}

#pragma region Shape queries

SurfaceDistance FindSurfaceDistance(const Solid& solid, const glm::vec3 point) {
    return std::visit([&](const auto& shape) { return FindDistance(solid, shape, point); }, solid.Shape);
}

SurfaceDistance FindContact(const Solid& solid, const glm::vec3 from, const glm::vec3 to, const float radius) {
    if (const auto* const mesh{std::get_if<SolidMesh>(&solid.Shape)}) {
        return FindMeshDistance(solid, *mesh, from, to, glm::length(to - from) + radius);
    }
    return FindSurfaceDistance(solid, to);
}

float FindBoundingRadius(const Solid& solid) {
    return std::visit([](const auto& shape) { return FindShapeBoundingRadius(shape); }, solid.Shape);
}

#pragma endregion
