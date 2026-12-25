#include "Box.h"

#include "Math/Math.h"

#include "glm/common.hpp"

#include <algorithm>
#include <limits>

Box Box::FromCenterHalfExtents(const glm::vec3 center, const glm::vec3 halfExtents) {
    return Box{center - halfExtents, center + halfExtents};
}

// Not a huge box but an inverted one: no point is both >= Min and <= Max, and the first box that it is grown with is the result as it is.
Box Box::Empty() {
    return Box{glm::vec3{std::numeric_limits<float>::max()}, glm::vec3{std::numeric_limits<float>::lowest()}};
}

Box::Box(const glm::vec3 min, const glm::vec3 max) : Min{min}, Max{max} {}

Box::Box(const std::span<const glm::vec3> vertices) : Box{Empty()} {
    for (const auto v : vertices) {
        Min.x = std::min(Min.x, v.x);
        Min.y = std::min(Min.y, v.y);
        Min.z = std::min(Min.z, v.z);

        Max.x = std::max(Max.x, v.x);
        Max.y = std::max(Max.y, v.y);
        Max.z = std::max(Max.z, v.z);
    }
}

void Box::Grow(const Box& other) {
    Min = glm::min(Min, other.Min);
    Max = glm::max(Max, other.Max);
}

#pragma region Getters

glm::vec3 Box::GetCenter() const {
    return (Min + Max) * 0.5f;
}

glm::vec3 Box::GetHalfExtents() const {
    return (Max - Min) * 0.5f;
}

glm::vec3 Box::GetSize() const {
    return Max - Min;
}

std::array<glm::vec3, 8> Box::GetVertices() const {
    return {
        glm::vec3{Min.x, Min.y, Min.z},
        glm::vec3{Max.x, Min.y, Min.z},
        glm::vec3{Min.x, Max.y, Min.z},
        glm::vec3{Max.x, Max.y, Min.z},
        glm::vec3{Min.x, Min.y, Max.z},
        glm::vec3{Max.x, Min.y, Max.z},
        glm::vec3{Min.x, Max.y, Max.z},
        glm::vec3{Max.x, Max.y, Max.z}
    };
}

#pragma endregion

#pragma region Queries

bool Box::Intersect(const Box& other) const {
    if ((Min.x > other.Max.x) || (other.Min.x > Max.x)){
        return false;
    }

    if ((Min.y > other.Max.y) || (other.Min.y > Max.y)){
        return false;
    }

    if ((Min.z > other.Max.z) || (other.Min.z > Max.z)){
        return false;
    }

    return true;
}

bool Box::Contains(const Box& other) const {
    return Math::IsLesserOrEqual(Min.x, other.Min.x) && Math::IsGreaterOrEqual(Max.x, other.Max.x) &&
           Math::IsLesserOrEqual(Min.y, other.Min.y) && Math::IsGreaterOrEqual(Max.y, other.Max.y) &&
           Math::IsLesserOrEqual(Min.z, other.Min.z) && Math::IsGreaterOrEqual(Max.z, other.Max.z);
}

#pragma endregion
