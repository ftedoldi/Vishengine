#pragma once

#include "Math/Math.h"

#include "glm/common.hpp"
#include "glm/vec3.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <span>

struct Box {
    glm::vec3 Min{};

    glm::vec3 Max{};

    static Box FromCenterHalfWidth(const glm::vec3 center, const glm::vec3 halfWidth) {
        return Box{center - halfWidth, center + halfWidth};
    }

    // The box with nothing in it, to Grow from. It is not a huge box but an inverted one: Min is the largest float and Max the lowest,
    // so no point is both >= Min and <= Max, and the first box that it is grown with is the result as it is. Box{} would not do: it
    // holds the origin, and growing it stretches every result to the origin.
    static Box Empty() {
        return Box{glm::vec3{std::numeric_limits<float>::max()}, glm::vec3{std::numeric_limits<float>::lowest()}};
    }

    Box() = default;

    Box(const glm::vec3 min, const glm::vec3 max) : Min{min}, Max{max} {}

    explicit Box(const std::span<const glm::vec3> vertices) : Box{Empty()} {
        for (const auto v : vertices) {
            Min.x = std::min(Min.x, v.x);
            Min.y = std::min(Min.y, v.y);
            Min.z = std::min(Min.z, v.z);

            Max.x = std::max(Max.x, v.x);
            Max.y = std::max(Max.y, v.y);
            Max.z = std::max(Max.z, v.z);
        }
    }

    // The smallest box that holds this one and other.
    void Grow(const Box& other) {
        Min = glm::min(Min, other.Min);
        Max = glm::max(Max, other.Max);
    }

    [[nodiscard]] glm::vec3 GetCenter() const {
        return (Min + Max) * 0.5f;
    }

    [[nodiscard]] glm::vec3 GetExtent() const {
        return (Max - Min) * 0.5f;
    }

    [[nodiscard]] glm::vec3 GetSize() const {
        return Max - Min;
    }

    [[nodiscard]] std::array<glm::vec3, 8> GetVertices() const {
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

    [[nodiscard]] bool Intersect(const Box& other) const {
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

    // Up to rounding: a box that was computed from this one (moved and moved back, grown by nothing) is still inside.
    [[nodiscard]] bool Contains(const Box& other) const {
        return Math::IsLesserOrEqual(Min.x, other.Min.x) && Math::IsGreaterOrEqual(Max.x, other.Max.x) &&
               Math::IsLesserOrEqual(Min.y, other.Min.y) && Math::IsGreaterOrEqual(Max.y, other.Max.y) &&
               Math::IsLesserOrEqual(Min.z, other.Min.z) && Math::IsGreaterOrEqual(Max.z, other.Max.z);
    }

};