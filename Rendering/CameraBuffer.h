#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <glm/mat4x4.hpp>

/**
 * \brief The camera that the shaders draw with.
 */
class CameraBuffer {
public:
    /**
     * \brief Makes a camera, which sees nothing until it is set.
     * \param device The GPU device. It outlives the camera.
     */
    explicit CameraBuffer(GpuDevice& device);

    /**
     * \brief Makes the next draws be seen from a viewpoint, until another one is set.
     * \param viewTransform From the world to the view.
     * \param projectionMatrix From the view to clip space.
     */
    void Set(const Transform& viewTransform, const glm::mat4& projectionMatrix);

private:
    GpuDevice& _device;

    GpuBuffer _buffer;
};
