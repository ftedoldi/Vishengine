#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <glm/mat4x4.hpp>

/// @brief The camera that the shaders draw with: see Camera.glsl.
class CameraBuffer {
public:
    explicit CameraBuffer(GpuDevice& device);

    /// @brief The next draws are seen with this view and this projection, until others are set.
    void Set(const Transform& viewTransform, const glm::mat4& projectionMatrix);

private:
    GpuDevice& _device;

    GpuBuffer _buffer;
};
