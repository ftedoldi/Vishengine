#include "ComputePipeline.h"

#include "Check.h"
#include "Context.h"
#include "ShaderModule.h"

ComputePipeline::ComputePipeline(const Context& context, const VkDescriptorSetLayout descriptorSetLayout, const std::string_view shaderFile,
                                 const uint32_t pushConstantBytes)
    : _context{context} {
    const VkDevice device{_context.GetDevice()};

    // The push constants of a pipeline are a range of bytes that a stage reads.
    const VkPushConstantRange pushConstants{.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0, .size = pushConstantBytes};
    const VkPipelineLayoutCreateInfo layoutInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &descriptorSetLayout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &pushConstants,
    };
    Check(vkCreatePipelineLayout(device, &layoutInfo, nullptr, &_layout), "vkCreatePipelineLayout");

    const VkShaderModule shader{CreateShaderModule(device, shaderFile)};
    const VkComputePipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader, .pName = "main"},
        .layout = _layout,
    };
    Check(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &_pipeline), "vkCreateComputePipelines");
    vkDestroyShaderModule(device, shader, nullptr);
}

ComputePipeline::~ComputePipeline() {
    vkDestroyPipeline(_context.GetDevice(), _pipeline, nullptr);
    vkDestroyPipelineLayout(_context.GetDevice(), _layout, nullptr);
}

#pragma region Getters

VkPipeline ComputePipeline::GetHandle() const {
    return _pipeline;
}

VkPipelineLayout ComputePipeline::GetLayout() const {
    return _layout;
}

#pragma endregion
