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
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Camera) Camera {
    CameraType Type{CameraType::Perspective};

    /**
     * \brief The vertical field of view of a perspective camera, in degrees, from 1 to 179.
     */
    VE_FIELD(.Label = "Field of view", .Tooltip = "How much it sees from top to bottom, when it is a perspective", .Speed = 0.2f, .Min = 1.f,
             .Max = 179.f, .Format = "%.1f°")
    float FovDegrees{45.f};

    VE_FIELD(.Label = "Near plane", .Speed = 0.01f, .Min = 0.001f, .Max = 100000.f, .Below = "FarPlaneZDistance")
    float NearPlaneZDistance{0.1f};

    VE_FIELD(.Label = "Far plane", .Speed = 1.f, .Min = 0.001f, .Max = 100000.f, .Above = "NearPlaneZDistance", .Format = "%.1f")
    float FarPlaneZDistance{300.f};

    /**
     * \brief Finds how the camera projects what it sees.
     * \param aspectRatio The width of the view divided by its height, more than 0. An orthographic camera does not use
     *  it.
     * \return The matrix from the space of the camera to clip space, whose depth goes as VE::DepthRange says.
     */
    [[nodiscard]] glm::mat4 GetProjectionMatrix(float aspectRatio) const;
};
