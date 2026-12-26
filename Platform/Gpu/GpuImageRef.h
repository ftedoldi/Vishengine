#pragma once

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>

/**
 * \brief An image as the commands remember it, also while the GpuImage that owns it is moved. It owns nothing.
 */
struct GpuImageRef {
    VkImage Handle{};
    VkImageView View{};
    GpuFormat Format{GpuFormat::RGBA8};
    uint32_t MipLevels{1};
    uint32_t Layers{1};
    GpuImageUsage Usage{GpuImageUsage::Sampled};
};

/**
 * \brief An image, and the sampler that the shaders read it with. It owns nothing.
 */
struct GpuTextureRef {
    GpuImageRef Image{};
    VkSampler Sampler{};
};

/**
 * \brief One level of an image, which a compute shader writes. It owns nothing.
 */
struct GpuStorageImageRef {
    GpuImageRef Image{};
    VkImageView LevelView{};
};

namespace VE::Gpu {

/**
 * \brief Describes an image for the commands.
 * \param image The image to describe.
 * \return The description, valid until the image is destroyed.
 */
[[nodiscard]] GpuImageRef RefTo(const GpuImage& image);

/**
 * \brief Tells the layout in which the shaders read an image.
 * \param image The image.
 * \return The layout.
 */
[[nodiscard]] VkImageLayout ReadLayoutOf(const GpuImageRef& image);

}
