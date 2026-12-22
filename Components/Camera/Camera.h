#pragma once

#include <glm/glm.hpp>

/**
 * \brief How a camera shows what is far.
 */
enum class CameraType {
    /**
     * \brief What is further is smaller.
     */
    Perspective,

    /**
     * \brief What is further is as large. The camera sees one unit in width and one in height.
     */
    Orthographic,
};

/**
 * \brief The settings of a camera. Where it is and where it looks, along its -Z, is in its transform.
 */
struct Camera {
    CameraType Type{CameraType::Perspective};

    /**
     * \brief The vertical field of view of a perspective camera, in degrees, from 1 to 179.
     */
    float FovDegrees{};
    float NearPlaneZDistance{};
    float FarPlaneZDistance{};

    /**
     * \brief Finds how the camera projects what it sees.
     * \param aspectRatio The width of the view divided by its height, more than 0. An orthographic camera does not use
     *  it.
     * \return The matrix from the space of the camera to clip space, whose depth goes from 0 to 1.
     */
    [[nodiscard]] glm::mat4 GetProjectionMatrix(float aspectRatio) const;
};
