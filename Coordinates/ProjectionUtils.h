#pragma once

#include <glm/mat4x4.hpp>

/**
 * \brief The matrices of what a view sees: from its space, where it looks along -Z, to clip space, whose depth goes as
 *  VE::DepthRange says. Every projection is made here.
 */
namespace ProjectionUtils {

/**
 * \brief Makes the projection of a view where what is further is smaller.
 * \param verticalFov How much it sees from top to bottom, in radians, more than 0 and less than pi.
 * \param aspectRatio The width of the view divided by its height, more than 0.
 * \param nearDistance How far the nearest thing that it sees is, more than 0.
 * \param farDistance How far the farthest one is, more than the nearest.
 * \return The matrix.
 */
[[nodiscard]] glm::mat4 MakePerspective(float verticalFov, float aspectRatio, float nearDistance, float farDistance);

/**
 * \brief Makes the projection of a view that sees a box, where what is further is as large.
 * \param left Where the box begins along X.
 * \param right Where it ends along X.
 * \param bottom Where it begins along Y.
 * \param top Where it ends along Y.
 * \param nearDistance How far in front of the view it begins. Negative for behind it.
 * \param farDistance How far in front of the view it ends.
 * \return The matrix.
 */
[[nodiscard]] glm::mat4 MakeOrthographic(float left, float right, float bottom, float top, float nearDistance, float farDistance);

}
