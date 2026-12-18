#include "CameraBuffer.h"

#include "Shaders/GlslShaders/Bindings.h"

#include <glad/gl.h>

namespace {

// The Camera block of Camera.glsl (std140), in the same order.
struct CameraData {
    glm::mat4 Projection{1.f};
    glm::mat4 View{1.f};
};

static_assert(sizeof(CameraData) == 128, "CameraData must match its std140 layout in Camera.glsl");

}

CameraBuffer::CameraBuffer() {
    glNamedBufferStorage(_buffer.GetId(), sizeof(CameraData), nullptr, GL_DYNAMIC_STORAGE_BIT);
}

void CameraBuffer::Set(const Transform& viewTransform, const glm::mat4& projectionMatrix) {
    const CameraData camera{.Projection = projectionMatrix, .View = viewTransform.ToMatrix()};
    glNamedBufferSubData(_buffer.GetId(), 0, sizeof(camera), &camera);
    glBindBufferBase(GL_UNIFORM_BUFFER, VE::Bindings::CameraBinding, _buffer.GetId());
}
