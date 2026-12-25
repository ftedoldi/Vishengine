#pragma once

#include "DataStructures/Plane.h"
#include "Physics/Colliders/Solid.h"

#include <glm/vec3.hpp>

#include <span>

/**
 * \brief The colliders that stop some particles, all in the same space. It does not own them.
 */
struct ColliderSet {
    std::span<const Plane> Planes{};

    std::span<const Solid> Solids{};
};

/**
 * \brief Finds how to move some points, all by the same, so that they are out of the colliders.
 * \param colliders The colliders.
 * \param points The points, in the same space as the colliders.
 * \param radius How far from the colliders each point has to be, in meters.
 * \return How far to move the points, 0 when they are already out. Where the colliders leave no room, they may still be
 *  in one of them.
 */
[[nodiscard]] glm::vec3 FindDepenetration(const ColliderSet& colliders, std::span<const glm::vec3> points, float radius);
