#pragma once

#include "Platform/Gpu/VulkanForward.h"

#include <cstdint>

enum class TextureFilter : uint8_t {
    Nearest,
    Linear,
};

enum class TextureWrap : uint8_t {
    Repeat,
    ClampToEdge,
    ClampToBorder,
};

/// @brief What is read outside an image with ClampToBorder.
enum class TextureBorder : uint8_t {
    OpaqueBlack,
    OpaqueWhite,
};

/// @brief How a shader reads an image.
struct GpuSamplerDesc {
    TextureFilter MinFilter{TextureFilter::Linear};
    TextureFilter MagFilter{TextureFilter::Linear};
    /// @brief Between two levels of the mipmap chain, when it is used.
    TextureFilter MipmapFilter{TextureFilter::Nearest};
    TextureWrap WrapU{TextureWrap::ClampToEdge};
    TextureWrap WrapV{TextureWrap::ClampToEdge};
    TextureBorder Border{TextureBorder::OpaqueBlack};
    /// @brief The shader gets whether the depth it gives is less than or equal to the one in the image (sampler2DShadow).
    bool Compare{false};
    /// @brief Whether all the levels of the mipmap chain are used.
    bool UsesMipmaps{false};

    bool operator==(const GpuSamplerDesc&) const = default;
};

/// @brief A sampler that the device keeps (GpuDevice::GetSampler): it owns nothing, and is copied freely.
class GpuSampler {
public:
    GpuSampler() = default;

    explicit GpuSampler(VkSampler sampler);

    [[nodiscard]] VkSampler GetHandle() const;

    bool operator==(const GpuSampler&) const = default;

private:
    VkSampler _sampler{};
};
