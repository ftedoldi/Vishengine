#include "VulkanTypes.h"

#include "Platform/Gpu/GpuBindings.h"

#include <utility>

namespace VE::Vulkan {

#pragma region Buffers

VkBufferUsageFlags ToVulkan(const GpuBufferUsage usage) {
    VkBufferUsageFlags flags{VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    flags |= HasAny(usage, GpuBufferUsage::Storage) ? VK_BUFFER_USAGE_STORAGE_BUFFER_BIT : 0;
    flags |= HasAny(usage, GpuBufferUsage::Uniform) ? VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT : 0;
    flags |= HasAny(usage, GpuBufferUsage::Vertex) ? VK_BUFFER_USAGE_VERTEX_BUFFER_BIT : 0;
    flags |= HasAny(usage, GpuBufferUsage::Index) ? VK_BUFFER_USAGE_INDEX_BUFFER_BIT : 0;
    flags |= HasAny(usage, GpuBufferUsage::Indirect) ? VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT : 0;
    return flags;
}

VkDescriptorType DescriptorTypeOf(const uint32_t binding) {
    switch (VE::Bindings::KindOf(binding)) {
        case GpuBindingKind::StorageBuffer:
            return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        case GpuBindingKind::UniformBuffer:
            return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        case GpuBindingKind::Sampler:
        case GpuBindingKind::CubeSampler:
        case GpuBindingKind::DepthSampler:
            return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        case GpuBindingKind::StorageImage:
            return VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    }
    std::unreachable();
}

VkFormat ToVulkan(const GpuVertexFormat format) {
    switch (format) {
        case GpuVertexFormat::Float2:
            return VK_FORMAT_R32G32_SFLOAT;
        case GpuVertexFormat::Float3:
            return VK_FORMAT_R32G32B32_SFLOAT;
    }
    std::unreachable();
}

#pragma endregion

#pragma region Images

VkFormat ToVulkan(const GpuFormat format) {
    switch (format) {
        case GpuFormat::R8:
            return VK_FORMAT_R8_UNORM;
        case GpuFormat::RG8:
            return VK_FORMAT_R8G8_UNORM;
        case GpuFormat::RGBA8:
            return VK_FORMAT_R8G8B8A8_UNORM;
        case GpuFormat::RGBA8Srgb:
            return VK_FORMAT_R8G8B8A8_SRGB;
        case GpuFormat::BGRA8:
            return VK_FORMAT_B8G8R8A8_UNORM;
        case GpuFormat::RGB10A2:
            return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
        case GpuFormat::RGBA16Float:
            return VK_FORMAT_R16G16B16A16_SFLOAT;
        case GpuFormat::R16Float:
            return VK_FORMAT_R16_SFLOAT;
        case GpuFormat::R32Float:
            return VK_FORMAT_R32_SFLOAT;
        case GpuFormat::R32UInt:
            return VK_FORMAT_R32_UINT;
        case GpuFormat::Depth32:
            return VK_FORMAT_D32_SFLOAT;
    }
    std::unreachable();
}

VkImageUsageFlags ToVulkan(const GpuImageUsage usage) {
    VkImageUsageFlags flags{VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    flags |= HasAny(usage, GpuImageUsage::Sampled) ? VK_IMAGE_USAGE_SAMPLED_BIT : 0;
    flags |= HasAny(usage, GpuImageUsage::ColorAttachment) ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0;
    flags |= HasAny(usage, GpuImageUsage::DepthAttachment) ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : 0;
    flags |= HasAny(usage, GpuImageUsage::Storage) ? VK_IMAGE_USAGE_STORAGE_BIT : 0;
    return flags;
}

VkImageAspectFlags AspectOf(const GpuFormat format) {
    return VE::Formats::IsDepth(format) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
}

VkImageLayout ReadLayoutOf(const GpuFormat format, const GpuImageUsage usage) {
    // A level can be written while another is read: they all have the layout that does for both.
    if (HasAny(usage, GpuImageUsage::Storage)) {
        return VK_IMAGE_LAYOUT_GENERAL;
    }
    return VE::Formats::IsDepth(format) ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

#pragma endregion

#pragma region Samplers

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

#pragma endregion

#pragma region Pipelines

VkPipelineBindPoint ToVulkan(const GpuPipelineKind kind) {
    return kind == GpuPipelineKind::Compute ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
}

VkPrimitiveTopology ToVulkan(const GpuTopology topology) {
    return topology == GpuTopology::Lines ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
}

VkCompareOp ToVulkan(const GpuDepthTest test) {
    return test == GpuDepthTest::Equal ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_GREATER;
}

#pragma endregion

}
