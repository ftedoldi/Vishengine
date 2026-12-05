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

// A solid that the colliding particles stay out of. Only who put it there moves it.
struct Solid {
    SolidKind Kind{SolidKind::Sphere};

    // Of its center.
    glm::vec3 Position{0.f};

    // Of a box and of a capsule: their axes are the ones of the world turned by this.
    glm::quat Rotation{0.f, 0.f, 0.f, 1.f};

    // Box: half its sides. Sphere: x is the radius. Capsule: x the radius, y half its axis. Mesh: x is its scale.
    glm::vec3 HalfSize{0.5f};

    // Of a mesh, in its own space. Kept alive by who made the solid.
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

// motion: of the point, seen from the solid; reach: how far beyond it a mesh is looked for. Only a mesh reads them, as it
// has no inside. See Docs/Physics.md.
[[nodiscard]] SolidSurface FindSurface(const Solid& solid, glm::vec3 point, glm::vec3 motion = glm::vec3{0.f},
                                       float reach = std::numeric_limits<float>::max());

// How far from its center a solid reaches, at the most.
[[nodiscard]] float FindReach(const Solid& solid);

#pragma endregion
