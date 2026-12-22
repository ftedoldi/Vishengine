#pragma once

#include "DataStructures/Box.h"

#include "entt/entity/entity.hpp"
#include "glm/vec3.hpp"

#include <limits>
#include <optional>

/**
 * \brief A ray: where it begins, where it goes and how far.
 */
struct Ray {
    glm::vec3 Origin{};

    /**
     * \brief Where the ray goes. The distances along the ray are in units of its length.
     */
    glm::vec3 Direction{0.f, 0.f, -1.f};

    /**
     * \brief How far the ray goes from its origin.
     */
    float MaxDistance{std::numeric_limits<float>::max()};
};

/**
 * \brief What a ray hit, and where.
 */
struct RaycastHit {
    entt::entity Entity{entt::null};

    /**
     * \brief How far along the ray, from its origin.
     */
    float Distance{};

    /**
     * \brief The place where the ray hit, in the space of the ray.
     */
    glm::vec3 Point{};
};

namespace Raycaster {

/**
 * \brief Finds where a ray enters a box.
 * \param ray The ray.
 * \param box The box, in the space of the ray.
 * \return The distance along the ray, 0 when it begins inside the box. Nothing when it does not get to the box.
 */
[[nodiscard]] std::optional<float> IntersectBox(const Ray& ray, const Box& box);

}
