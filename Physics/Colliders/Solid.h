#pragma once

#include "Physics/Colliders/TriangleBvh.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <variant>

#pragma region Shapes

/**
 * \brief A sphere.
 */
struct SolidSphere {
    /**
     * \brief The radius of the sphere, in meters.
     */
    float Radius{0.5f};
};

/**
 * \brief A box.
 */
struct SolidBox {
    /**
     * \brief Half the length of its sides, along each axis, in meters.
     */
    glm::vec3 HalfExtents{0.5f};
};

/**
 * \brief A cylinder along the Y axis, with a half sphere at each end.
 */
struct SolidCapsule {
    /**
     * \brief The radius of the cylinder and of the half spheres, in meters.
     */
    float Radius{0.5f};

    /**
     * \brief Half the distance between the centers of the two half spheres, in meters.
     */
    float HalfLength{0.f};
};

/**
 * \brief The triangles of a mesh, each with two sides: a surface, with nothing inside.
 */
struct SolidMesh {
    /**
     * \brief How large it is along each axis of its triangles, more than 0.
     */
    glm::vec3 Scale{1.f};

    /**
     * \brief The triangles, in the space of the solid before it is scaled. They outlive the solid. Null for none:
     *  nothing touches it.
     */
    const TriangleBvh* Triangles{};
};

/**
 * \brief The shape of a solid: one of these kinds. It is around the center of the solid, along its axes, which turn
 *  with it.
 */
using SolidShape = std::variant<SolidSphere, SolidBox, SolidCapsule, SolidMesh>;

#pragma endregion

/**
 * \brief A solid that the colliding particles stay out of. Nothing pushes it: only who put it there moves it.
 */
struct Solid {
    SolidShape Shape{};

    /**
     * \brief The place of its center, in meters, in the same space as the particles.
     */
    glm::vec3 Position{0.f};

    glm::quat Rotation{0.f, 0.f, 0.f, 1.f};
};

/**
 * \brief How far a point is from the surface of a solid, and the normal of the surface there.
 */
struct SurfaceDistance {
    /**
     * \brief The direction out of the solid, from the point of its surface that is the nearest. Of length 1, in the
     *  space that the solid is in.
     */
    glm::vec3 Normal{};

    /**
     * \brief How far the point is from there, in meters, negative inside.
     */
    float Distance{};
};

#pragma region Shape queries

/**
 * \brief Finds how far a point is from the surface of a solid. A mesh has no inside: the distance from it is never
 *  negative.
 * \param solid The solid.
 * \param point The point, in the same space as the solid.
 * \return The distance and the normal. The distance is the largest float for a mesh without triangles.
 */
[[nodiscard]] SurfaceDistance FindSurfaceDistance(const Solid& solid, glm::vec3 point);

/**
 * \brief Finds how far a particle that moved in a substep is from the surface of a solid. If it went through a mesh,
 *  the normal is on the side it came from.
 * \param solid The solid, where it is now.
 * \param from Where the center of the particle was when the substep began, as seen from the solid: the motion of the
 *  solid is left out.
 * \param to Where the center of the particle is, in the same space as the solid.
 * \param radius The radius of the particle, in meters. A mesh is looked for no further than this plus the way of the
 *  particle.
 * \return The distance of the center and the normal. The distance is the largest float when a mesh is not near.
 */
[[nodiscard]] SurfaceDistance FindContact(const Solid& solid, glm::vec3 from, glm::vec3 to, float radius);

/**
 * \brief Finds how far from its center a solid reaches, at the most.
 * \param solid The solid.
 * \return The distance, in meters, 0 for a mesh without triangles.
 */
[[nodiscard]] float FindBoundingRadius(const Solid& solid);

#pragma endregion
