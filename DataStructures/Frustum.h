#pragma once

#include "Box.h"
#include "Plane.h"

#include "glm/glm.hpp"

#include <array>

/**
 * \brief The part of space that a view sees.
 */
struct Frustum {
    /**
     * \brief The planes around it. Their normals point to the inside.
     */
    std::array<Plane, 6> Planes{};
};

namespace FrustumUtils {

/**
 * \brief How much of a box is in a frustum.
 */
enum class Intersection { Outside, Partial, Inside };

/**
 * \brief Finds the frustum of a view.
 * \param viewProjectionMatrix The matrix of the view, perspective or orthographic, to a clip space whose depth goes as
 *  VE::DepthRange says.
 * \return The frustum, in the space that the matrix transforms from.
 */
Frustum FromMatrix(const glm::mat4& viewProjectionMatrix);

#pragma region Culling

/**
 * \brief Tells whether a box may be seen in a frustum. A box that may be seen is never missed.
 * \param box The box, in the space of the frustum.
 * \param frustum The frustum.
 * \return Whether some of the box is inside. It is also true for a few boxes that are just outside.
 */
bool IntersectsFrustum(const Box& box, const Frustum& frustum);

/**
 * \brief Tells how much of a box is in a frustum.
 * \param box The box, in the space of the frustum.
 * \param frustum The frustum.
 * \return How much of the box is inside. A few boxes that are just outside are told to be Partial.
 */
Intersection ClassifyAABB(const Box& box, const Frustum& frustum);

#pragma endregion

}