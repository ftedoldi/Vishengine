#include "StretchedTransform.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <initializer_list>

namespace {

// The largest difference from the identity that is only rounding.
constexpr float Rounding{1e-4f};

// The direction of the first vector that has one. The last always does.
glm::vec3 FindDirection(const std::initializer_list<glm::vec3> vectors) {
    const auto* const found{std::ranges::find_if(vectors, [](const glm::vec3 vector) { return glm::length(vector) > 1e-6f; })};
    return glm::normalize(found != vectors.end() ? *found : *(vectors.end() - 1));
}

// The rotation that is nearest to the axes of a matrix, taken in order. An axis without length is at right angles to the others.
glm::mat3 FindRotation(const glm::mat3& axes) {
    const auto x{FindDirection({axes[0], glm::cross(axes[1], axes[2]), {1.f, 0.f, 0.f}})};
    const auto perpendicular{glm::abs(x.y) < 0.9f ? glm::vec3{0.f, 1.f, 0.f} : glm::vec3{0.f, 0.f, 1.f}};
    const auto y{FindDirection({axes[1] - x * glm::dot(axes[1], x), glm::cross(axes[2], x), perpendicular - x * glm::dot(perpendicular, x)})};
    return {x, y, glm::cross(x, y)};
}

bool IsNearIdentity(const glm::mat3& matrix) {
    const auto difference{matrix - glm::mat3{1.f}};
    return std::ranges::all_of(std::initializer_list{difference[0], difference[1], difference[2]},
                               [](const glm::vec3 column) { return glm::length(column) < Rounding; });
}

}

StretchedTransform StretchedTransform::FromMatrix(const glm::mat4& matrix) {
    const glm::mat3 axes{matrix};
    const auto scale{(glm::length(axes[0]) + glm::length(axes[1]) + glm::length(axes[2])) / 3.f};
    if (scale == 0.f) {
        return {.Place = Transform{glm::vec3{matrix[3]}, glm::quat{0.f, 0.f, 0.f, 1.f}, 0.f}};
    }
    const auto ofSizeOne{axes / scale};
    // A rotation reflects nothing: it is the one of the axes turned the other way.
    const auto rotation{FindRotation(glm::determinant(ofSizeOne) < 0.f ? -ofSizeOne : ofSizeOne)};
    const auto stretch{glm::transpose(rotation) * ofSizeOne};
    return {.Place = Transform{glm::vec3{matrix[3]}, glm::quat_cast(rotation), scale}, .Stretch = IsNearIdentity(stretch) ? glm::mat3{1.f} : stretch};
}
