#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstdint>

// The shaders know them by these numbers: see ParticleColliders.glsl.
enum class SolidKind : uint8_t {
    Sphere = 0,
    Box = 1,
    // A cylinder along its Y axis, with a half sphere at each end.
    Capsule = 2,
};

// A solid that the colliding particles of a solver stay out of: a sphere, a box or a capsule. Nothing moves it but who put it
// there.
struct Solid {
    SolidKind Kind{SolidKind::Sphere};

    // Of its center.
    glm::vec3 Position{0.f};

    // Of a box and of a capsule: their axes are the ones of the world turned by this.
    glm::quat Rotation{0.f, 0.f, 0.f, 1.f};

    // Half the sides of a box, along its axes. For a sphere, x is its radius. For a capsule, x is its radius and y half the
    // length of its axis, between the centers of its two round ends.
    glm::vec3 HalfSize{0.5f};
};

// Where a point is with respect to the surface of a solid.
struct SolidSurface {
    // The way out of the solid from the point, or from the solid to the point.
    glm::vec3 Normal{};

    // How far from the surface the point is: negative when it is inside.
    float Distance{};
};

[[nodiscard]] SolidSurface FindSurface(const Solid& solid, glm::vec3 point);

// How far from its center a solid reaches, at the most.
[[nodiscard]] float FindReach(const Solid& solid);
