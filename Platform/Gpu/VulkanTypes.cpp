#include "VulkanTypes.h"

#include "Platform/Gpu/GpuBindings.h"

#include <utility>

namespace VE::Vulkan {

VkDescriptorType DescriptorTypeOf(const uint32_t binding) {
    switch (VE::Bindings::KindOf(binding)) {
        case GpuBindingKind::StorageBuffer:
            return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        case GpuBindingKind::UniformBuffer:
            return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        case GpuBindingKind::Sampler:
        case GpuBindingKind::DepthSampler:
            return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    }
    std::unreachable();
}

VkFormat ToVulkan(const GpuFormat format) {
    switch (format) {
        case GpuFormat::R8:
            return VK_FORMAT_R8_UNORM;
        case GpuFormat::RG8:
            return VK_FORMAT_R8G8_UNORM;
        case GpuFormat::RGBA8:
            return VK_FORMAT_R8G8B8A8_UNORM;
        case GpuFormat::BGRA8:
            return VK_FORMAT_B8G8R8A8_UNORM;
        case GpuFormat::R32UInt:
            return VK_FORMAT_R32_UINT;
        case GpuFormat::Depth32:
            return VK_FORMAT_D32_SFLOAT;
    }
    std::unreachable();
}

VkFilter ToVulkan(const TextureFilter filter) {
    return filter == TextureFilter::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
}

VkSamplerMipmapMode ToMipmapMode(const TextureFilter filter) {
    return filter == TextureFilter::Nearest ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
}

VkSamplerAddressMode ToVulkan(const TextureWrap wrap) {
    switch (wrap) {
        case TextureWrap::Repeat:
            return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case TextureWrap::ClampToEdge:
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case TextureWrap::ClampToBorder:
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    }
    std::unreachable();
}

VkBorderColor ToVulkan(const TextureBorder border) {
    return border == TextureBorder::OpaqueBlack ? VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK : VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
}

}
