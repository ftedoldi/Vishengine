#pragma once

#include "Box.h"
#include "Plane.h"

#include "glm/glm.hpp"

#include <array>

struct Frustum {
    std::array<Plane, 6> Planes{};
};

namespace FrustumUtils {

enum class Intersection { Outside, Partial, Inside };

// The frustum of a view-projection matrix (perspective or orthographic), in the space the matrix transforms from.
Frustum FromMatrix(const glm::mat4& viewProjectionMatrix);

#pragma region Culling

bool IntersectsFrustum(const Box& box, const Frustum& frustum);

Intersection ClassifyAABB(const Box& box, const Frustum& frustum);

#pragma endregion

}