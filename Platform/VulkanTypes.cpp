#include "VulkanTypes.h"

#include "Platform/GpuBindings.h"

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

}
