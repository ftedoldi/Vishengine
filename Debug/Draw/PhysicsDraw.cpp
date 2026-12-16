#include "PhysicsDraw.h"

#include "Physics/Colliders/TriangleBvh.h"
#include "Physics/Gpu/GpuParticleSolver.h"

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>

#include <array>
#include <cmath>
#include <variant>

namespace {

constexpr glm::vec3 ConstraintColor{1.f, 0.6f, 0.1f};

constexpr glm::vec3 ParticleColor{0.3f, 0.8f, 1.f};

constexpr glm::vec3 PlaneColor{0.5f, 0.5f, 0.6f};

// The grid drawn on a plane: lines this far apart, as many on each side of its entity.
constexpr float PlaneGridSpacing{1.f};

constexpr int PlaneGridHalfLines{5};

// The sides of the circles drawn around a sphere.
constexpr int SphereCircleSides{24};

std::array<glm::vec3, 3> FindAxes(const glm::quat rotation) {
    return {rotation * glm::vec3{1.f, 0.f, 0.f}, rotation * glm::vec3{0.f, 1.f, 0.f}, rotation * glm::vec3{0.f, 0.f, 1.f}};
}

// A corner of the circle around center in the plane of first and second, of SphereCircleSides corners.
glm::vec3 FindCircleCorner(const glm::vec3 center, const float radius, const glm::vec3 first, const glm::vec3 second, const int corner) {
    const auto angle{glm::two_pi<float>() * static_cast<float>(corner) / static_cast<float>(SphereCircleSides)};
    return center + radius * (std::cos(angle) * first + std::sin(angle) * second);
}

// Three circles, one around each axis.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidSphere& sphere) {
    const auto axes{FindAxes(solid.Rotation)};
    for (auto axis{0uz}; axis < 3; ++axis) {
        const auto first{axes[(axis + 1) % 3]};
        const auto second{axes[(axis + 2) % 3]};
        for (int side{0}; side < SphereCircleSides; ++side) {
            lines.Add(FindCircleCorner(center, sphere.Radius, first, second, side), FindCircleCorner(center, sphere.Radius, first, second, side + 1), PlaneColor);
        }
    }
}

// Its twelve edges.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidBox& box) {
    const auto axes{FindAxes(solid.Rotation)};
    for (auto axis{0uz}; axis < 3; ++axis) {
        // The four along this axis.
        const auto along{axes[axis] * box.HalfExtents[static_cast<glm::length_t>(axis)]};
        const auto first{axes[(axis + 1) % 3] * box.HalfExtents[static_cast<glm::length_t>((axis + 1) % 3)]};
        const auto second{axes[(axis + 2) % 3] * box.HalfExtents[static_cast<glm::length_t>((axis + 2) % 3)]};
        for (const auto firstSide : {-1.f, 1.f}) {
            for (const auto secondSide : {-1.f, 1.f}) {
                const auto corner{center + first * firstSide + second * secondSide};
                lines.Add(corner - along, corner + along, PlaneColor);
            }
        }
    }
}

// A circle at each end, four lines between them, and two half circles over each end.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidCapsule& capsule) {
    const auto axes{FindAxes(solid.Rotation)};
    for (const auto end : {-1.f, 1.f}) {
        const auto endCenter{center + axes[1] * (end * capsule.HalfLength)};
        for (int side{0}; side < SphereCircleSides; ++side) {
            lines.Add(FindCircleCorner(endCenter, capsule.Radius, axes[0], axes[2], side), FindCircleCorner(endCenter, capsule.Radius, axes[0], axes[2], side + 1),
                      PlaneColor);
        }
        // Across its X and across its Z.
        for (const auto across : {axes[0], axes[2]}) {
            for (int side{0}; side < SphereCircleSides / 2; ++side) {
                lines.Add(FindCircleCorner(endCenter, capsule.Radius, across, axes[1] * end, side),
                          FindCircleCorner(endCenter, capsule.Radius, across, axes[1] * end, side + 1), PlaneColor);
            }
        }
    }
    const auto along{axes[1] * capsule.HalfLength};
    for (const auto side : {axes[0], -axes[0], axes[2], -axes[2]}) {
        lines.Add(center + side * capsule.Radius - along, center + side * capsule.Radius + along, PlaneColor);
    }
}

// The edges of the box of its triangles, in its space: as large as it is, where it is.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidMesh& mesh) {
    if (!mesh.Triangles) {
        return;
    }
    const auto corner{[&](const glm::vec3 which) {
        return center + solid.Rotation * (glm::mix(mesh.Triangles->GetLower(), mesh.Triangles->GetUpper(), which) * mesh.Scale);
    }};
    for (auto axis{0uz}; axis < 3; ++axis) {
        // The four along this axis.
        for (const auto first : {0.f, 1.f}) {
            for (const auto second : {0.f, 1.f}) {
                glm::vec3 from{0.f};
                from[static_cast<glm::length_t>((axis + 1) % 3)] = first;
                from[static_cast<glm::length_t>((axis + 2) % 3)] = second;
                auto to{from};
                to[static_cast<glm::length_t>(axis)] = 1.f;
                lines.Add(corner(from), corner(to), PlaneColor);
            }
        }
    }
}

glm::vec3 FindDrawnPosition(const ParticlesToDraw& particles, const uint32_t particle) {
    return glm::mix(particles.PreviousPositions[particle], particles.Positions[particle], particles.Alpha) + particles.Origin;
}

}

namespace VE::PhysicsDraw {

void AddBody(DebugLines& lines, const ParticlesToDraw& particles, const ParticleBody& body) {
    for (auto i{body.Constraints.First}; i < body.Constraints.First + body.Constraints.Count; ++i) {
        lines.Add(FindDrawnPosition(particles, particles.Constraints[i].First), FindDrawnPosition(particles, particles.Constraints[i].Second), ConstraintColor);
    }
    for (auto i{body.Particles.First}; i < body.Particles.First + body.Particles.Count; ++i) {
        if (particles.Radii[i] > 0.f) {
            const auto center{FindDrawnPosition(particles, i)};
            for (const auto axis : {glm::vec3{1.f, 0.f, 0.f}, glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, 0.f, 1.f}}) {
                lines.Add(center - axis * particles.Radii[i], center + axis * particles.Radii[i], ParticleColor);
            }
        }
    }
}

void AddPlane(DebugLines& lines, const Transform& world) {
    const auto right{world.Rotation * glm::vec3{1.f, 0.f, 0.f}};
    const auto forward{world.Rotation * glm::vec3{0.f, 0.f, 1.f}};
    constexpr auto halfSize{PlaneGridSpacing * static_cast<float>(PlaneGridHalfLines)};
    for (auto line{-PlaneGridHalfLines}; line <= PlaneGridHalfLines; ++line) {
        const auto offset{PlaneGridSpacing * static_cast<float>(line)};
        lines.Add(world.Position + right * offset - forward * halfSize, world.Position + right * offset + forward * halfSize, PlaneColor);
        lines.Add(world.Position + forward * offset - right * halfSize, world.Position + forward * offset + right * halfSize, PlaneColor);
    }
}

void AddSolid(DebugLines& lines, const Solid& solid, const glm::vec3 center) {
    std::visit([&](const auto& shape) { DrawShape(lines, solid, center, shape); }, solid.Shape);
}

ParticleLines MakeParticleLines(GpuParticleSolver& solver, const float alpha, const glm::vec3 origin) {
    if (solver.GetParticleCount() == 0) {
        return {};
    }
    // Also the free places: particles that do not collide, constraints of no length.
    return {.PositionBuffer = solver.GetPositionBuffer(),
            .PreviousPositionBuffer = solver.GetPreviousPositionBuffer(),
            .RadiusBuffer = solver.GetVelocityBuffer(),
            .ConstraintBuffer = solver.GetDrawnConstraintBuffer(),
            .ParticleCount = static_cast<uint32_t>(solver.GetParticleCount()),
            .ConstraintCount = static_cast<uint32_t>(solver.GetDistanceConstraints().size()),
            .Alpha = alpha,
            .Origin = origin,
            .ConstraintColor = ConstraintColor,
            .ParticleColor = ParticleColor};
}

}
