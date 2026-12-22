#pragma once

#include "glm/gtc/quaternion.hpp"
#include "glm/glm.hpp"

/**
 * \brief A place in space: a position, a rotation and a scale, which is the same along every axis. The scale is
 *  applied first, then the rotation, then the position.
 */
struct Transform {
    /**
     * \brief Makes a transform. Without arguments it changes nothing.
     * \param position Where the origin goes.
     * \param rotation The rotation around the origin.
     * \param scale The scale, the same along every axis.
     */
    explicit Transform(glm::vec3 position = {0.f, 0.f, 0.f}, glm::quat rotation = {0.f, 0.f, 0.f, 1.f}, float scale = 1.f);

#pragma region Composition

    /**
     * \brief Combines this transform with one that is relative to it.
     * \param otherTransform A transform relative to this one, e.g. of a child.
     * \return The other transform, relative to what this one is relative to.
     */
    [[nodiscard]] Transform Cumulate(const Transform& otherTransform) const;

    /**
     * \brief Finds the transform that undoes this one, whose scale is not 0.
     * \return The opposite transform.
     */
    [[nodiscard]] Transform Invert() const;

#pragma endregion

#pragma region Conversions

    /**
     * \brief Applies the transform to a position.
     * \param position The position, in the space of the transform.
     * \return The position, in the space that the transform is in.
     */
    [[nodiscard]] glm::vec3 TransformPosition(glm::vec3 position) const;

    /**
     * \brief Writes the transform as a matrix.
     * \return The matrix, which does the same to a position.
     */
    [[nodiscard]] glm::mat4 ToMatrix() const;

#pragma endregion

    glm::vec3 Position{};

    glm::quat Rotation{};

    float Scale{1.f};
};
