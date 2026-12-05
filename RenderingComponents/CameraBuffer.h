#pragma once

#include "Coordinates/Transform.h"
#include "Platform/GlBuffer.h"

#include <glm/mat4x4.hpp>

// The camera that the shaders draw with (Camera.glsl): one uniform buffer, written for each view before it is drawn.
class CameraBuffer {
public:
    CameraBuffer();

    // Also binds it where the shaders read it, until another view is set.
    void Set(const Transform& viewTransform, const glm::mat4& projectionMatrix);

private:
    GlBuffer _buffer{GlBuffer::Create()};
};
