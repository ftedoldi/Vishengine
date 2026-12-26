#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/GpuImageRef.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/VulkanMemory.h"

/**
 * \brief What the numbers of the shaders hold while nothing is bound to them: a buffer of zeros, a white texel, a far
 *  depth, a texel to write.
 */
class GpuPlaceholders {
public:
    /**
     * \brief Makes the placeholders, which are still to be filled.
     * \param device The GPU device. It outlives the placeholders.
     */
    explicit GpuPlaceholders(GpuDevice& device);

    /**
     * \brief Records the commands that fill the placeholders, and leaves the images as the shaders read them. Once,
     *  before they are used.
     * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
     * \param layouts The layouts of the images, which it keeps up to date.
     */
    void Fill(VkCommandBuffer commandBuffer, GpuImageLayouts& layouts);

#pragma region Getters

    /**
     * \brief Tells whether the commands that fill the placeholders were recorded.
     * \return Whether they were.
     */
    [[nodiscard]] bool IsFilled() const;

    /**
     * \brief Gives the buffer of zeros.
     * \return The handle of a buffer as large as any block of a shader.
     */
    [[nodiscard]] VkBuffer GetBuffer() const;

    /**
     * \brief Gives the white texel.
     * \return The image, with a sampler.
     */
    [[nodiscard]] GpuTextureRef GetColor() const;

    /**
     * \brief Gives the cube map that is black in every direction.
     * \return The image, with a sampler.
     */
    [[nodiscard]] GpuTextureRef GetCubeMap() const;

    /**
     * \brief Gives the texel with the farthest depth.
     * \return The image, with a sampler that compares as the one of a shadow map does.
     */
    [[nodiscard]] GpuTextureRef GetDepth() const;

    /**
     * \brief Gives the texel that can be written, and is never read.
     * \return The only level of its image.
     */
    [[nodiscard]] GpuStorageImageRef GetStorageImage() const;

#pragma endregion

private:
    // An image of one texel, or one for each side of a cube map.
    struct Texel {
        Texel(GpuDevice& device, const GpuImageSpec& spec, const GpuSamplerDesc& sampler);

        VE::Vulkan::UniqueImage Image{};
        VE::Vulkan::Unique<VkImageView> View{};
        GpuTextureRef Ref{};
    };

    VE::Vulkan::AllocatedBuffer _buffer;

    Texel _color;

    Texel _cubeMap;

    Texel _depth;

    Texel _storageImage;

    bool _isFilled{false};
};
