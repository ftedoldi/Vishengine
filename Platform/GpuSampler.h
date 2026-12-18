#pragma once

#include <vulkan/vulkan_core.h>

// How a shader reads an image: filtering, what is outside it, comparing with a depth. OpenGL keeps it in the texture or in a sampler object.
struct GpuSamplerDesc {
    VkFilter MinFilter{VK_FILTER_LINEAR};
    VkFilter MagFilter{VK_FILTER_LINEAR};
    VkSamplerMipmapMode MipmapMode{VK_SAMPLER_MIPMAP_MODE_NEAREST};
    VkSamplerAddressMode WrapU{VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
    VkSamplerAddressMode WrapV{VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
    // The border of ClampToBorder, one of the colors that Vulkan has.
    VkBorderColor Border{VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK};
    // Compares the depth that is read with the one given (LEQUAL), as sampler2DShadow does.
    bool Compare{false};
    // Whether the sampler uses all the levels of the mipmap chain.
    bool UsesMipmaps{false};

    bool operator==(const GpuSamplerDesc&) const = default;
};
