#pragma once

#include <vulkan/vulkan_core.h>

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

// What is read outside an image with ClampToBorder.
enum class TextureBorder : uint8_t {
    OpaqueBlack,
    OpaqueWhite,
};

// How a shader reads an image: filtering, what is outside it, comparing with a depth. OpenGL keeps it in the texture or in a sampler object.
struct GpuSamplerDesc {
    TextureFilter MinFilter{TextureFilter::Linear};
    TextureFilter MagFilter{TextureFilter::Linear};
    // Between two levels of the mipmap chain, when it is used.
    TextureFilter MipmapFilter{TextureFilter::Nearest};
    TextureWrap WrapU{TextureWrap::ClampToEdge};
    TextureWrap WrapV{TextureWrap::ClampToEdge};
    TextureBorder Border{TextureBorder::OpaqueBlack};
    // Compares the depth that is read with the one given (less or equal), as sampler2DShadow does.
    bool Compare{false};
    // Whether the sampler uses all the levels of the mipmap chain.
    bool UsesMipmaps{false};

    bool operator==(const GpuSamplerDesc&) const = default;
};

// A sampler of the device, which made it for a GpuSamplerDesc and keeps it (GpuDevice::GetSampler). It names the sampler and owns
// nothing: it is copied freely.
class GpuSampler {
public:
    GpuSampler() = default;

    explicit GpuSampler(VkSampler sampler);

    [[nodiscard]] VkSampler GetHandle() const;

    bool operator==(const GpuSampler&) const = default;

private:
    VkSampler _sampler{};
};
