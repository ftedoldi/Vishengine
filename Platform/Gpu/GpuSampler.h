#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>

/**
 * \brief What is read between the texels of an image: the nearest one, or a mix of the ones around.
 */
enum class TextureFilter : uint8_t {
    Nearest,
    Linear,
};

/**
 * \brief What is read outside an image: the image again, the texels of its edge, or a border.
 */
enum class TextureWrap : uint8_t {
    Repeat,
    ClampToEdge,
    ClampToBorder,
};

/**
 * \brief What is read outside an image with ClampToBorder.
 */
enum class TextureBorder : uint8_t {
    OpaqueBlack,
    OpaqueWhite,
};

/**
 * \brief How a shader reads an image.
 */
struct GpuSamplerDesc {
    TextureFilter MinFilter{TextureFilter::Linear};
    TextureFilter MagFilter{TextureFilter::Linear};

    /**
     * \brief What is read between two levels of the mipmap chain, when it is used.
     */
    TextureFilter MipmapFilter{TextureFilter::Nearest};

    TextureWrap WrapU{TextureWrap::ClampToEdge};
    TextureWrap WrapV{TextureWrap::ClampToEdge};
    TextureBorder Border{TextureBorder::OpaqueBlack};

    /**
     * \brief Whether reading compares: the shader gives a depth, and gets whether it is as near as the one in the
     *  image, or nearer (sampler2DShadow).
     */
    bool Compare{false};

    /**
     * \brief Whether all the levels of the mipmap chain are used, or only the first.
     */
    bool UsesMipmaps{false};

    bool operator==(const GpuSamplerDesc&) const = default;
};

/**
 * \brief A sampler that the device keeps. It owns nothing, and is copied freely.
 */
class GpuSampler {
public:
    GpuSampler() = default;

    /**
     * \brief Refers to a sampler.
     * \param sampler The Vulkan sampler. It outlives this.
     */
    explicit GpuSampler(VkSampler sampler);

    /**
     * \brief Gives the Vulkan sampler.
     * \return The handle, null when it refers to none.
     */
    [[nodiscard]] VkSampler GetHandle() const;

    bool operator==(const GpuSampler&) const = default;

private:
    VkSampler _sampler{};
};
