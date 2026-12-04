#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <limits>

class TriangleBvh;

// The shaders know them by these numbers: see ParticleColliders.glsl.
enum class SolidKind : uint8_t {
    Sphere = 0,
    Box = 1,
    // A cylinder along its Y axis, with a half sphere at each end.
    Capsule = 2,
    // The triangles of a mesh, each with two sides: a surface, with nothing inside. See FindSurface().
    Mesh = 3,
};

// A solid that the colliding particles of a solver stay out of: a sphere, a box, a capsule, or the surface of a mesh. Nothing
// moves it but who put it there.
struct Solid {
    SolidKind Kind{SolidKind::Sphere};

    // Of its center.
    glm::vec3 Position{0.f};

    // Of a box and of a capsule: their axes are the ones of the world turned by this.
    glm::quat Rotation{0.f, 0.f, 0.f, 1.f};

    // Half the sides of a box, along its axes. For a sphere, x is its radius. For a capsule, x is its radius and y half the
    // length of its axis, between the centers of its two round ends. For a mesh, x is how many times larger than its triangles
    // say it is.
    glm::vec3 HalfSize{0.5f};

    // Of a mesh: its triangles, in its own space. Kept alive by who made the solid, for as long as a solver has it.
    const TriangleBvh* Shape{};
};

// Where a point is with respect to the surface of a solid.
struct SolidSurface {
    // The way out of the solid from the point, or from the solid to the point.
    glm::vec3 Normal{};

    // How far from the surface the point is: negative when it is inside.
    float Distance{};
};

#pragma region Shape queries

// A mesh is a surface without an inside: what tells the two sides of it is where the point comes from. motion: how the point
// moved to get where it is, seen from the solid. The surface is then the plane through the point of the mesh that was the nearest
// to where the point was, facing it: a point that went through a triangle with that motion is behind that plane, and is taken
// back to the side it came from. reach: how near a mesh is looked for, beyond that motion; when it has nothing that near, the
// distance is the largest number. (Contact planes found where the motion begins, as the ones of NVIDIA Flex and of Lewin,
// "Cloth Self Collision with Predictive Contacts", GDC 2018.) The other kinds read neither.
[[nodiscard]] SolidSurface FindSurface(const Solid& solid, glm::vec3 point, glm::vec3 motion = glm::vec3{0.f},
                                       float reach = std::numeric_limits<float>::max());

// How far from its center a solid reaches, at the most.
[[nodiscard]] float FindReach(const Solid& solid);

#pragma endregion
