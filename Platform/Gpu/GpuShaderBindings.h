#pragma once

#include "Platform/Gpu/GpuBindingLayout.h"
#include "Platform/Gpu/GpuBindings.h"
#include "Platform/Gpu/GpuBoundBuffer.h"
#include "Platform/Gpu/GpuImageRef.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuPlaceholders.h"

#include <array>
#include <cstdint>
#include <span>

/// @brief What the shaders find at each number of Bindings.h. What is bound stays bound, also in the next command buffer.
class GpuShaderBindings {
public:
    /// @brief Every number holds its placeholder.
    explicit GpuShaderBindings(const GpuPlaceholders& placeholders);

#pragma region Binding

    void BindBuffer(uint32_t binding, const GpuBoundBuffer& buffer);

    void BindTexture(uint32_t binding, const GpuTextureRef& texture);

    /// @brief The number holds its placeholder.
    void UnbindTexture(uint32_t binding);

    /// @brief What is bound to a buffer is bound to another storage of it.
    void SetStorage(uint64_t bufferId, VkBuffer storage);

    /// @brief The numbers that hold an image hold their placeholder.
    void Unbind(VkImage image);

#pragma endregion

#pragma region Recording

    /// @brief The command buffer has none of them: another one was begun, or something else bound its own.
    void Invalidate();

    /// @brief Records the bindings that the next draws or dispatches lack.
    void Push(VkCommandBuffer commandBuffer, const GpuBindingLayout& layout, GpuPipelineKind kind);

#pragma endregion

    [[nodiscard]] std::span<const GpuTextureRef> GetTextures() const;

private:
    void _markDirty(uint32_t binding);

    const GpuPlaceholders& _placeholders;

    std::array<GpuBoundBuffer, VE::Bindings::BufferCount> _buffers{};

    // From the number FirstSamplerBinding on.
    std::array<GpuTextureRef, VE::Bindings::SamplerCount> _textures{};

    // The numbers, as bits, that the command buffer lacks. Draws and dispatches have their own: the index is the GpuPipelineKind.
    std::array<uint32_t, 2> _dirty{};
};
