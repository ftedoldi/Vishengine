#pragma once

#include "Physics/Colliders/TriangleBvh.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <variant>

#pragma region Shapes

// Each kind of solid has only its own sizes, in its own space: its axes are the ones of the world turned by the rotation of the solid.

struct SolidSphere {
    float Radius{0.5f};
};

struct SolidBox {
    // Half its sides.
    glm::vec3 HalfExtents{0.5f};
};

// A cylinder along its Y axis, with a half sphere at each end.
struct SolidCapsule {
    float Radius{0.5f};

    // Half the length of its axis, between the centers of its two half spheres.
    float HalfLength{0.f};
};

// The triangles of a mesh, each with two sides: a surface, with nothing inside. See FindContact().
struct SolidMesh {
    // How much larger than its triangles it is.
    float Scale{1.f};

    // Kept alive by who made the solid.
    const TriangleBvh* Triangles{};
};

// The shaders know each kind by its place here: see ParticleColliders.glsl.
using SolidShape = std::variant<SolidSphere, SolidBox, SolidCapsule, SolidMesh>;

#pragma endregion

// A solid that the colliding particles stay out of. Only who put it there moves it.
struct Solid {
    SolidShape Shape{};

    // Of its center.
    glm::vec3 Position{0.f};

    glm::quat Rotation{0.f, 0.f, 0.f, 1.f};
};

// How far a point is from the surface of a solid, and which way is out.
struct SurfaceDistance {
    // Out of the solid, from the point of its surface that is the nearest.
    glm::vec3 WayOut{};

    // From that point of the surface to the point, along WayOut: negative inside.
    float Distance{};
};

#pragma region Shape queries

// A mesh has no inside: the distance to its nearest point, never negative.
[[nodiscard]] SurfaceDistance FindSurfaceDistance(const Solid& solid, glm::vec3 point);

// Of a particle of this radius that went from `from` to `to` in a substep, as the solid sees it. A sphere, a box, a capsule:
// FindSurfaceDistance(to). A mesh: its side is the one where the particle was, so one that went through a triangle is taken
// back; it is looked for only as far as the particle went, plus its radius. See Docs/Physics.md.
[[nodiscard]] SurfaceDistance FindContact(const Solid& solid, glm::vec3 from, glm::vec3 to, float radius);

// How far from its center a solid reaches, at the most.
[[nodiscard]] float FindReach(const Solid& solid);

#pragma endregion
