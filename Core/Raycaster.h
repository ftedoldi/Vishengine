#pragma once

#include "DataStructures/Box.h"

#include "entt/entity/entity.hpp"
#include "glm/vec3.hpp"

#include <limits>
#include <optional>

struct Ray {
    glm::vec3 Origin{};
    glm::vec3 Direction{0.f, 0.f, -1.f};
    float MaxDistance{std::numeric_limits<float>::max()};
};

struct RaycastHit {
    entt::entity Entity{entt::null};
    float Distance{};
    glm::vec3 Point{};
};

namespace Raycaster {

// The distance along the ray at which it enters the box (0 if it starts inside), if it does within MaxDistance.
[[nodiscard]] std::optional<float> IntersectBox(const Ray& ray, const Box& box);

}
