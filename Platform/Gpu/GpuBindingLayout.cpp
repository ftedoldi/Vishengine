#include "GpuBindingLayout.h"

#include "Platform/Gpu/GpuBindings.h"
#include "Platform/Gpu/VulkanCalls.h"
#include "Platform/Gpu/VulkanTypes.h"
#include "Shaders/PushConstants.h"

#include <vulkan/vulkan.h>

#include <array>
#include <cassert>

namespace {

using VE::Bindings::BindingCount;
using VE::Vulkan::AllShaderStages;
using VE::Vulkan::Unique;

// The resources are pushed in the command buffer: no set of them is allocated.
Unique<VkDescriptorSetLayout> MakeSetLayout(const VkDevice device) {
    std::array<VkDescriptorSetLayoutBinding, BindingCount> bindings{};
    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        bindings[binding] = {
            .binding = binding, .descriptorType = VE::Vulkan::DescriptorTypeOf(binding), .descriptorCount = 1, .stageFlags = AllShaderStages};
    }
    const VkDescriptorSetLayoutCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };
    return VE::Vulkan::Create("vkCreateDescriptorSetLayout", vkCreateDescriptorSetLayout, device, info);
}

Unique<VkPipelineLayout> MakePipelineLayout(const VkDevice device, const VkDescriptorSetLayout setLayout) {
    constexpr VkPushConstantRange pushConstants{.stageFlags = AllShaderStages, .offset = 0, .size = VE::PushConstants::MaxBytes};
    const VkPipelineLayoutCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &setLayout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &pushConstants,
    };
    return VE::Vulkan::Create("vkCreatePipelineLayout", vkCreatePipelineLayout, device, info);
}

}

GpuBindingLayout::GpuBindingLayout(const VkDevice device)
    : _setLayout{MakeSetLayout(device)},
      _pipelineLayout{MakePipelineLayout(device, _setLayout.get())},
      _pushDescriptorSet{reinterpret_cast<PFN_vkCmdPushDescriptorSetKHR>(vkGetDeviceProcAddr(device, "vkCmdPushDescriptorSetKHR"))} {}

void GpuBindingLayout::Push(const VkCommandBuffer commandBuffer, const GpuPipelineKind kind, const std::span<const VkWriteDescriptorSet> writes) const {
    _pushDescriptorSet(commandBuffer, VE::Vulkan::ToVulkan(kind), _pipelineLayout.get(), 0, static_cast<uint32_t>(writes.size()), writes.data());
}

void GpuBindingLayout::PushConstants(const VkCommandBuffer commandBuffer, const std::span<const std::byte> bytes) const {
    assert(bytes.size() <= VE::PushConstants::MaxBytes);
    vkCmdPushConstants(commandBuffer, _pipelineLayout.get(), AllShaderStages, 0, static_cast<uint32_t>(bytes.size()), bytes.data());
}

VkPipelineLayout GpuBindingLayout::GetPipelineLayout() const {
    return _pipelineLayout.get();
}
