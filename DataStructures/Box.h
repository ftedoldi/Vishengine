#pragma once

#include "glm/vec3.hpp"

#include <array>
#include <span>

/**
 * \brief A box aligned to the axes. The default one holds only the origin.
 */
struct Box {
    glm::vec3 Min{};

    glm::vec3 Max{};

    /**
     * \brief Makes a box from its center.
     * \param center The center of the box.
     * \param halfExtents Half the size of the box along each axis, not negative.
     * \return The box.
     */
    static Box FromCenterHalfExtents(glm::vec3 center, glm::vec3 halfExtents);

    /**
     * \brief Makes a box with nothing in it, to grow until it holds what is needed. Box{} is not empty: it holds the
     *  origin.
     * \return A box without a center or a size, which becomes the first box that it is grown with.
     */
    static Box Empty();

    Box() = default;

    /**
     * \brief Makes a box from two opposite corners.
     * \param min The corner with the smallest coordinates.
     * \param max The corner with the largest coordinates.
     */
    Box(glm::vec3 min, glm::vec3 max);

    /**
     * \brief Makes the smallest box that holds some points.
     * \param vertices The points. With none the box is Empty().
     */
    explicit Box(std::span<const glm::vec3> vertices);

    /**
     * \brief Makes the box large enough to hold another one too, and no larger.
     * \param other The box to hold. An empty one changes nothing.
     */
    void Grow(const Box& other);

#pragma region Getters

    /**
     * \brief Finds the center of the box.
     * \return The center.
     */
    [[nodiscard]] glm::vec3 GetCenter() const;

    /**
     * \brief Tells how far the box goes from its center along each axis.
     * \return Half the size of the box.
     */
    [[nodiscard]] glm::vec3 GetHalfExtents() const;

    /**
     * \brief Tells how large the box is.
     * \return The size of the box along each axis.
     */
    [[nodiscard]] glm::vec3 GetSize() const;

    /**
     * \brief Finds the corners of the box.
     * \return The corners: X changes at each of them, Y after two, Z after four.
     */
    [[nodiscard]] std::array<glm::vec3, 8> GetVertices() const;

#pragma endregion

#pragma region Queries

    /**
     * \brief Tells whether the box and another one have a point in common.
     * \param other The other box.
     * \return Whether they meet, also when they only touch.
     */
    [[nodiscard]] bool Intersect(const Box& other) const;

    /**
     * \brief Tells whether another box is inside this one, up to rounding: a box that was computed from this one,
     *  moved and moved back, still is.
     * \param other The other box.
     * \return Whether the other box is inside, or the same.
     */
    [[nodiscard]] bool Contains(const Box& other) const;

#pragma endregion

};