#pragma once

#include "Core/Reflection/Annotations.h"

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
struct VE_COMPONENT(.IsHiddenInInspector = true) Camera {
    CameraType Type{CameraType::Perspective};

    /**
     * \brief The vertical field of view of a perspective camera, in degrees, from 1 to 179.
     */
    VE_FIELD(.Min = 1.f, .Max = 179.f)
    float FovDegrees{45.f};

    VE_FIELD(.Min = 0.001f, .Max = 100000.f)
    float NearPlaneZDistance{0.1f};

    VE_FIELD(.Min = 0.001f, .Max = 100000.f)
    float FarPlaneZDistance{300.f};

    /**
     * \brief Finds how the camera projects what it sees.
     * \param aspectRatio The width of the view divided by its height, more than 0. An orthographic camera does not use
     *  it.
     * \return The matrix from the space of the camera to clip space, whose depth goes from 0 to 1.
     */
    [[nodiscard]] glm::mat4 GetProjectionMatrix(float aspectRatio) const;
};
