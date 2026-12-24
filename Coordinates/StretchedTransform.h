#pragma once

#include "Coordinates/Transform.h"

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

/**
 * \brief A matrix divided in a transform, which has one scale, and what no transform can do: Place * Stretch is the
 *  matrix.
 */
struct StretchedTransform {
    Transform Place{};

    /**
     * \brief What comes before the transform: sizes that are not the same along every axis, a shear, a reflection.
     *  Exactly the identity when there is none of it.
     */
    glm::mat3 Stretch{1.f};

    /**
     * \brief Divides a matrix. The scale of the transform is the mean of the sizes of the three axes.
     * \param matrix A matrix that ends with (0, 0, 0, 1).
     * \return The two parts. The transform is never a reflection.
     */
    [[nodiscard]] static StretchedTransform FromMatrix(const glm::mat4& matrix);
};
