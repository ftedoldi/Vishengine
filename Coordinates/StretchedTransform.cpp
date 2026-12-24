#include "StretchedTransform.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <initializer_list>

namespace {

// The largest difference between two stretches that is only rounding.
constexpr float Rounding{1e-4f};

// The direction of the first vector that has one. The last always does.
glm::vec3 FindDirection(const std::initializer_list<glm::vec3> vectors) {
    const auto* const found{std::ranges::find_if(vectors, [](const glm::vec3 vector) { return glm::length(vector) > 1e-6f; })};
    return glm::normalize(found != vectors.end() ? *found : *(vectors.end() - 1));
}

// Any vector at right angles to another. Without length when the other has none.
glm::vec3 FindPerpendicular(const glm::vec3 vector) {
    // From the axis that is the furthest from it.
    const auto isAlongY{glm::abs(vector.y) > 0.9f * glm::length(vector)};
    return glm::cross(vector, isAlongY ? glm::vec3{0.f, 0.f, 1.f} : glm::vec3{0.f, 1.f, 0.f});
}

// The rotation that is nearest to the axes of a matrix, taken in order. An axis without length is at right angles to the others. At least
// one has a length.
glm::mat3 FindRotation(const glm::mat3& axes) {
    const auto x{FindDirection({axes[0], glm::cross(axes[1], axes[2]), FindPerpendicular(axes[1]), FindPerpendicular(axes[2])})};
    const auto y{FindDirection({axes[1] - x * glm::dot(axes[1], x), glm::cross(axes[2], x), FindPerpendicular(x)})};
    return {x, y, glm::cross(x, y)};
}

}

StretchedTransform StretchedTransform::FromMatrix(const glm::mat4& matrix) {
    const glm::mat3 axes{matrix};
    const glm::vec3 scale{glm::length(axes[0]), glm::length(axes[1]), glm::length(axes[2])};
    const auto largest{std::max({scale.x, scale.y, scale.z})};
    if (largest == 0.f) {
        return {.Place = Transform{glm::vec3{matrix[3]}, glm::quat{0.f, 0.f, 0.f, 1.f}, 0.f}};
    }
    const auto ofSizeOne{axes / largest};
    // A rotation reflects nothing: it is the one of the axes turned the other way.
    const auto rotation{FindRotation(glm::determinant(ofSizeOne) < 0.f ? -ofSizeOne : ofSizeOne)};

    // What is left after the rotation and the scale. Along an axis without size it does not matter.
    auto stretch{glm::transpose(rotation) * axes};
    for (glm::length_t row{0}; row < 3; ++row) {
        for (glm::length_t column{0}; column < 3; ++column) {
            stretch[column][row] = scale[row] > 0.f ? stretch[column][row] / scale[row] : glm::mat3{1.f}[column][row];
        }
    }
    return {.Place = Transform{glm::vec3{matrix[3]}, glm::quat_cast(rotation), scale}, .Stretch = AreSameStretch(stretch, glm::mat3{1.f}) ? glm::mat3{1.f} : stretch};
}

bool AreSameStretch(const glm::mat3& first, const glm::mat3& second) {
    const auto difference{first - second};
    return std::ranges::all_of(std::initializer_list{difference[0], difference[1], difference[2]},
                               [](const glm::vec3 column) { return glm::length(column) < Rounding; });
}
