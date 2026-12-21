#include "GraphicsPipeline.h"

#include "Check.h"
#include "Context.h"
#include "ShaderModule.h"

#include <array>
#include <cstdint>

namespace {

VkPipelineShaderStageCreateInfo ShaderStage(const VkShaderStageFlagBits stage, const VkShaderModule module) {
    return {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = stage,
        .module = module,
        .pName = "main",
    };
}

VkPipeline CreateGraphicsPipeline(const VkDevice device, const VkPipelineLayout layout, const VkFormat colorFormat) {
    const VkShaderModule vertexShader{CreateShaderModule(device, "Triangle.vert.spv")};
    const VkShaderModule fragmentShader{CreateShaderModule(device, "Triangle.frag.spv")};
    const std::array stages{ShaderStage(VK_SHADER_STAGE_VERTEX_BIT, vertexShader), ShaderStage(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader)};

    // No vertex buffers: the corners are in the vertex shader.
    constexpr VkPipelineVertexInputStateCreateInfo vertexInput{.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    constexpr VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    // One viewport and one scissor, whose values are set when the commands are recorded (dynamic state below).
    constexpr VkPipelineViewportStateCreateInfo viewport{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .scissorCount = 1,
    };
    // As the OpenGL of the engine: back faces are culled, a front face is counter-clockwise (Core/Window.cpp:108-109).
    constexpr VkPipelineRasterizationStateCreateInfo rasterization{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_BACK_BIT,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    constexpr VkPipelineMultisampleStateCreateInfo multisample{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    constexpr VkPipelineColorBlendAttachmentState blendAttachment{
        .blendEnable = VK_FALSE,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    const VkPipelineColorBlendStateCreateInfo blend{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1,
        .pAttachments = &blendAttachment,
    };
    constexpr std::array dynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo dynamic{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data(),
    };

    // Instead of a render pass: the formats of the images that the pipeline writes.
    const VkPipelineRenderingCreateInfo rendering{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &colorFormat,
    };
    const VkGraphicsPipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = static_cast<uint32_t>(stages.size()),
        .pStages = stages.data(),
        .pVertexInputState = &vertexInput,
        .pInputAssemblyState = &inputAssembly,
        .pViewportState = &viewport,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pColorBlendState = &blend,
        .pDynamicState = &dynamic,
        .layout = layout,
    };
    VkPipeline pipeline{};
    Check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline), "vkCreateGraphicsPipelines");

    // The pipeline has what it needs of the shaders.
    vkDestroyShaderModule(device, vertexShader, nullptr);
    vkDestroyShaderModule(device, fragmentShader, nullptr);
    return pipeline;
}

}

GraphicsPipeline::GraphicsPipeline(const Context& context, const VkDescriptorSetLayout descriptorSetLayout, const VkFormat colorFormat)
    : _context{context} {
    // The layout of the pipeline: the sets of resources that its shaders read (the push constants would be here too).
    const VkPipelineLayoutCreateInfo layoutInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &descriptorSetLayout,
    };
    Check(vkCreatePipelineLayout(_context.GetDevice(), &layoutInfo, nullptr, &_layout), "vkCreatePipelineLayout");
    _pipeline = CreateGraphicsPipeline(_context.GetDevice(), _layout, colorFormat);
}

GraphicsPipeline::~GraphicsPipeline() {
    vkDestroyPipeline(_context.GetDevice(), _pipeline, nullptr);
    vkDestroyPipelineLayout(_context.GetDevice(), _layout, nullptr);
}

#pragma region Getters

VkPipeline GraphicsPipeline::GetHandle() const {
    return _pipeline;
}

VkPipelineLayout GraphicsPipeline::GetLayout() const {
    return _layout;
}

#pragma endregion
