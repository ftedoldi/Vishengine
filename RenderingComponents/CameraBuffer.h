#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"

#include <glm/mat4x4.hpp>

class GpuDevice;

// The camera that the shaders draw with (Camera.glsl): one uniform buffer, written for each view before it is drawn.
class CameraBuffer {
public:
    explicit CameraBuffer(GpuDevice& device);

    // Also binds it where the shaders read it, until another view is set.
    void Set(const Transform& viewTransform, const glm::mat4& projectionMatrix);

private:
    GpuDevice& _device;

    GpuBuffer _buffer;
};
