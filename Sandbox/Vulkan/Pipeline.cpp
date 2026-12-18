#include "Pipeline.h"

#include "Check.h"
#include "Context.h"
#include "Platform/Paths.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

// The SPIR-V of a shader, compiled when the sandbox is built, in the Shaders folder next to the executable.
std::vector<uint32_t> ReadSpirv(const std::filesystem::path& path) {
    std::ifstream stream{path, std::ios::binary | std::ios::ate};
    if (!stream) {
        throw std::runtime_error(std::format("Cannot open {}", Paths::ToUtf8(path)));
    }
    const auto bytes{static_cast<std::size_t>(stream.tellg())};
    if (bytes == 0 || bytes % sizeof(uint32_t) != 0) {
        throw std::runtime_error(std::format("{} is not SPIR-V: its size is not a number of 32-bit words", Paths::ToUtf8(path)));
    }
    std::vector<uint32_t> words(bytes / sizeof(uint32_t));
    stream.seekg(0);
    stream.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(bytes));
    return words;
}

// A shader as the driver takes it. Only needed while the pipeline is made.
VkShaderModule CreateShaderModule(const VkDevice device, const std::string_view file) {
    const std::vector<uint32_t> code{ReadSpirv(Paths::GetExecutableDirectory() / "Shaders" / file)};
    const VkShaderModuleCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = code.size() * sizeof(uint32_t),
        .pCode = code.data(),
    };
    VkShaderModule module{};
    Check(vkCreateShaderModule(device, &info, nullptr, &module), "vkCreateShaderModule");
    return module;
}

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
    const VkPipelineVertexInputStateCreateInfo vertexInput{.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    const VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    // One viewport and one scissor, whose values are set when the commands are recorded (dynamic state below).
    const VkPipelineViewportStateCreateInfo viewport{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .scissorCount = 1,
    };
    // As the OpenGL of the engine: back faces are culled, a front face is counter-clockwise (Core/Window.cpp:108-109).
    const VkPipelineRasterizationStateCreateInfo rasterization{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_BACK_BIT,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    const VkPipelineMultisampleStateCreateInfo multisample{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    const VkPipelineColorBlendAttachmentState blendAttachment{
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

Pipeline::Pipeline(const Context& context, const VkFormat colorFormat) : _context{context} {
    const VkPipelineLayoutCreateInfo layoutInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    Check(vkCreatePipelineLayout(_context.GetDevice(), &layoutInfo, nullptr, &_layout), "vkCreatePipelineLayout");
    _pipeline = CreateGraphicsPipeline(_context.GetDevice(), _layout, colorFormat);
}

Pipeline::~Pipeline() {
    vkDestroyPipeline(_context.GetDevice(), _pipeline, nullptr);
    vkDestroyPipelineLayout(_context.GetDevice(), _layout, nullptr);
}

VkPipeline Pipeline::GetHandle() const {
    return _pipeline;
}
