#include "GpuSamplerCache.h"

#include "Platform/Gpu/VulkanCalls.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <algorithm>

namespace {

VE::Vulkan::Unique<VkSampler> MakeSampler(const VkDevice device, const GpuSamplerDesc& description) {
    using VE::Vulkan::ToVulkan;
    const VkSamplerCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = ToVulkan(description.MagFilter),
        .minFilter = ToVulkan(description.MinFilter),
        .mipmapMode = VE::Vulkan::ToMipmapMode(description.MipmapFilter),
        .addressModeU = ToVulkan(description.WrapU),
        .addressModeV = ToVulkan(description.WrapV),
        .addressModeW = ToVulkan(description.WrapV),
        .compareEnable = description.Compare ? VK_TRUE : VK_FALSE,
        .compareOp = VK_COMPARE_OP_GREATER_OR_EQUAL,
        .minLod = 0.f,
        .maxLod = description.UsesMipmaps ? VK_LOD_CLAMP_NONE : 0.f,
        .borderColor = ToVulkan(description.Border),
    };
    return VE::Vulkan::Create("vkCreateSampler", vkCreateSampler, device, info);
}

}

GpuSamplerCache::GpuSamplerCache(const VkDevice device) : _device{device} {}

GpuSampler GpuSamplerCache::Get(const GpuSamplerDesc& description) {
    auto found{std::ranges::find(_samplers, description, &decltype(_samplers)::value_type::first)};
    if (found == _samplers.end()) {
        found = _samplers.emplace(found, description, MakeSampler(_device, description));
    }
    return GpuSampler{found->second.get()};
}
