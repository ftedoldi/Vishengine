#include "GpuVertexBindings.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cassert>

GpuVertexBindings::GpuVertexBindings(const VkBuffer placeholder) : _indices{.Storage = placeholder} {
    _vertices.fill({.Storage = placeholder});
}

#pragma region Binding

void GpuVertexBindings::BindVertices(const uint32_t binding, const GpuBoundBuffer& buffer) {
    assert(binding < _vertices.size());
    _vertices[binding] = buffer;
    _areVerticesPushed = false;
}

void GpuVertexBindings::BindIndices(const GpuBoundBuffer& buffer) {
    _indices = buffer;
    _areIndicesPushed = false;
}

void GpuVertexBindings::SetStorage(const uint64_t bufferId, const VkBuffer storage) {
    for (GpuBoundBuffer& buffer : _vertices) {
        if (buffer.Id == bufferId) {
            buffer.Storage = storage;
            _areVerticesPushed = false;
        }
    }
    if (_indices.Id == bufferId) {
        _indices.Storage = storage;
        _areIndicesPushed = false;
    }
}

#pragma endregion

#pragma region Recording

void GpuVertexBindings::Invalidate() {
    _areVerticesPushed = false;
    _areIndicesPushed = false;
}

void GpuVertexBindings::Push(const VkCommandBuffer commandBuffer) {
    if (!_areVerticesPushed) {
        std::array<VkBuffer, VE::Gpu::MaxVertexBuffers> buffers{};
        std::array<VkDeviceSize, VE::Gpu::MaxVertexBuffers> offsets{};
        std::ranges::transform(_vertices, buffers.begin(), &GpuBoundBuffer::Storage);
        std::ranges::transform(_vertices, offsets.begin(), &GpuBoundBuffer::Offset);
        vkCmdBindVertexBuffers(commandBuffer, 0, static_cast<uint32_t>(buffers.size()), buffers.data(), offsets.data());
        _areVerticesPushed = true;
    }
    if (!_areIndicesPushed) {
        vkCmdBindIndexBuffer(commandBuffer, _indices.Storage, _indices.Offset, VK_INDEX_TYPE_UINT32);
        _areIndicesPushed = true;
    }
}

#pragma endregion
