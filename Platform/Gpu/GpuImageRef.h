#pragma once

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>

/// @brief An image as the commands remember it, also while the GpuImage that owns it is moved.
struct GpuImageRef {
    VkImage Handle{};
    VkImageView View{};
    GpuFormat Format{GpuFormat::RGBA8};
    uint32_t MipLevels{1};
};

/// @brief An image, and the sampler that the shaders read it with.
struct GpuTextureRef {
    GpuImageRef Image{};
    VkSampler Sampler{};
};

namespace VE::Gpu {

[[nodiscard]] GpuImageRef RefTo(const GpuImage& image);

}
