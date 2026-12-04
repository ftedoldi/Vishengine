#pragma once

#include "glm/vec3.hpp"

#include <array>
#include <span>

struct Box {
    glm::vec3 Min{};

    glm::vec3 Max{};

    static Box FromCenterHalfWidth(glm::vec3 center, glm::vec3 halfWidth);

    // The box with nothing in it, to Grow from. It is not a huge box but an inverted one: Min is the largest float and Max the lowest,
    // so no point is both >= Min and <= Max, and the first box that it is grown with is the result as it is. Box{} would not do: it
    // holds the origin, and growing it stretches every result to the origin.
    static Box Empty();

    Box() = default;

    Box(glm::vec3 min, glm::vec3 max);

    explicit Box(std::span<const glm::vec3> vertices);

    // The smallest box that holds this one and other.
    void Grow(const Box& other);

#pragma region Getters

    [[nodiscard]] glm::vec3 GetCenter() const;

    [[nodiscard]] glm::vec3 GetExtent() const;

    [[nodiscard]] glm::vec3 GetSize() const;

    [[nodiscard]] std::array<glm::vec3, 8> GetVertices() const;

#pragma endregion

#pragma region Queries

    [[nodiscard]] bool Intersect(const Box& other) const;

    // Up to rounding: a box that was computed from this one (moved and moved back, grown by nothing) is still inside.
    [[nodiscard]] bool Contains(const Box& other) const;

#pragma endregion

};