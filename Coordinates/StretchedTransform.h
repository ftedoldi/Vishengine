#pragma once

#include "Coordinates/Transform.h"

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

/**
 * \brief A matrix divided in a transform and what no transform can do: Place * Stretch is the matrix.
 */
struct StretchedTransform {
    Transform Place{};

    /**
     * \brief What comes before the transform: a skew, a reflection. Exactly the identity when there is none of it.
     */
    glm::mat3 Stretch{1.f};

    /**
     * \brief Divides a matrix.
     * \param matrix A matrix that ends with (0, 0, 0, 1).
     * \return The two parts. The transform is never a reflection: its scale is how long each axis of the matrix is.
     */
    [[nodiscard]] static StretchedTransform FromMatrix(const glm::mat4& matrix);
};

/**
 * \brief Tells whether two stretches do the same to a mesh, but for rounding.
 * \param first The Stretch of a StretchedTransform.
 * \param second The other one.
 * \return Whether they are the same.
 */
[[nodiscard]] bool AreSameStretch(const glm::mat3& first, const glm::mat3& second);
