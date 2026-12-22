#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/GpuImageRef.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/VulkanMemory.h"

/// @brief What the numbers of the shaders hold while nothing is bound to them: a buffer of zeros, a white texel, a far depth.
class GpuPlaceholders {
public:
    explicit GpuPlaceholders(GpuDevice& device);

    /// @brief Records the commands that fill them, and leaves the images as the shaders read them. Once, before they are used.
    void Fill(VkCommandBuffer commandBuffer, GpuImageLayouts& layouts);

#pragma region Getters

    [[nodiscard]] bool IsFilled() const;

    /// @brief As large as any block of a shader.
    [[nodiscard]] VkBuffer GetBuffer() const;

    [[nodiscard]] GpuTextureRef GetColor() const;

    /// @brief Its sampler compares, as the one of a shadow map does.
    [[nodiscard]] GpuTextureRef GetDepth() const;

#pragma endregion

private:
    // An image of one texel.
    struct Texel {
        VE::Vulkan::UniqueImage Image{};
        VE::Vulkan::Unique<VkImageView> View{};
        GpuTextureRef Ref{};
    };

    [[nodiscard]] static Texel _makeTexel(GpuDevice& device, GpuFormat format, const GpuSamplerDesc& sampler);

    VE::Vulkan::AllocatedBuffer _buffer;

    Texel _color;

    Texel _depth;

    bool _isFilled{false};
};
