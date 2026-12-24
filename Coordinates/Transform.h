#pragma once

#include "glm/gtc/quaternion.hpp"
#include "glm/glm.hpp"

/**
 * \brief A place in space: a scale along each axis, applied first, then a rotation, then a position. It never skews: see
 *  Cumulate().
 */
struct Transform {
    /**
     * \brief Makes a transform. Without arguments it changes nothing.
     * \param position Where the origin goes.
     * \param rotation The rotation around the origin.
     * \param scale The scale along each axis, before the rotation.
     */
    explicit Transform(glm::vec3 position = {0.f, 0.f, 0.f}, glm::quat rotation = {0.f, 0.f, 0.f, 1.f}, glm::vec3 scale = glm::vec3{1.f});

    /**
     * \brief Makes a transform that keeps the proportions.
     * \param position Where the origin goes.
     * \param rotation The rotation around the origin.
     * \param scale The scale, the same along every axis.
     */
    Transform(glm::vec3 position, glm::quat rotation, float scale);

#pragma region Composition

    /**
     * \brief Combines this transform with one that is relative to it. What is turned in something stretched is not skewed:
     *  it is stretched along its own axes.
     * \param otherTransform A transform relative to this one, e.g. of a child.
     * \return The other transform, relative to what this one is relative to.
     */
    [[nodiscard]] Transform Cumulate(const Transform& otherTransform) const;

    /**
     * \brief Finds what this transform is seen from another one: the opposite of Cumulate().
     * \param parent A transform relative to the same thing as this one. Along an axis without size nothing can be told.
     * \return The transform relative to the parent.
     */
    [[nodiscard]] Transform RelativeTo(const Transform& parent) const;

    /**
     * \brief Finds the transform that undoes the rotation and the position of this one, as what a camera sees through:
     *  its scale does not count.
     * \return The opposite transform, with a scale of 1.
     */
    [[nodiscard]] Transform InvertWithoutScale() const;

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

    /**
     * \brief Never negative: what is mirrored has it in its mesh, see StretchedTransform. 0 along an axis makes it flat.
     */
    glm::vec3 Scale{1.f};
};
