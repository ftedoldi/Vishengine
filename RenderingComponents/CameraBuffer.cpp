#include "CameraBuffer.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <span>

namespace {

// The Camera block of Camera.glsl (std140), in the same order.
struct CameraData {
    glm::mat4 Projection{1.f};
    glm::mat4 View{1.f};
};

static_assert(sizeof(CameraData) == 128, "CameraData must match its std140 layout in Camera.glsl");

}

CameraBuffer::CameraBuffer(GpuDevice& device) : _device{device}, _buffer{device, GpuBufferUsage::Uniform, sizeof(CameraData)} {}

void CameraBuffer::Set(const Transform& viewTransform, const glm::mat4& projectionMatrix) {
    const CameraData camera{.Projection = projectionMatrix, .View = viewTransform.ToMatrix()};
    _buffer.Update(0, std::span{&camera, 1});
    _device.GetCommands().BindUniformBuffer(VE::Bindings::CameraBinding, _buffer);
}
