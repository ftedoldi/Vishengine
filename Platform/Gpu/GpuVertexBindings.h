#pragma once

#include "Platform/Gpu/GpuBoundBuffer.h"
#include "Platform/Gpu/GpuConstants.h"

#include <array>
#include <cstdint>

/// @brief The buffers that the draws take the vertices and the indices from. What is bound stays bound, also in the next command buffer.
class GpuVertexBindings {
public:
    /// @param placeholder What a draw finds where nothing is bound.
    explicit GpuVertexBindings(VkBuffer placeholder);

#pragma region Binding

    void BindVertices(uint32_t binding, const GpuBoundBuffer& buffer);

    /// @param buffer Indices of 32 bits.
    void BindIndices(const GpuBoundBuffer& buffer);

    /// @brief What is bound to a buffer is bound to another storage of it.
    void SetStorage(uint64_t bufferId, VkBuffer storage);

#pragma endregion

#pragma region Recording

    /// @brief The command buffer has none of them: another one was begun, or something else bound its own.
    void Invalidate();

    /// @brief Records what the next draw lacks.
    void Push(VkCommandBuffer commandBuffer);

#pragma endregion

private:
    std::array<GpuBoundBuffer, VE::Gpu::MaxVertexBuffers> _vertices{};

    GpuBoundBuffer _indices{};

    bool _areVerticesPushed{false};

    bool _areIndicesPushed{false};
};
