#pragma once

#include "Coordinates/Transform.h"

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

/**
 * \brief A matrix decomposed into a transform and a skew: Transform * Skew is the matrix.
 */
struct DecomposedMatrix {
    Transform Transform{};

    /**
     * \brief What no transform can do, applied before it: a skew, which is also called shear, and a reflection. Exactly the
     *  identity when there is none.
     */
    glm::mat3 Skew{1.f};

    /**
     * \brief Decomposes a matrix.
     * \param matrix A matrix that ends with (0, 0, 0, 1).
     * \return The two parts. The transform is never a reflection: its scale is how long each axis of the matrix is.
     */
    [[nodiscard]] static DecomposedMatrix FromMatrix(const glm::mat4& matrix);
};

/**
 * \brief Tells whether two skews do the same to a mesh, but for rounding.
 * \param first The Skew of a DecomposedMatrix.
 * \param second The other one.
 * \return Whether they are the same.
 */
[[nodiscard]] bool AreSameSkew(const glm::mat3& first, const glm::mat3& second);
