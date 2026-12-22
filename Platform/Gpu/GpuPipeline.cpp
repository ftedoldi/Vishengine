#include "GpuPipeline.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanCheck.h"
#include "Platform/Gpu/VulkanTypes.h"
#include "Platform/Paths.h"

#include <vulkan/vulkan.h>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

using VE::Vulkan::Check;

std::vector<uint32_t> ReadSpirv(const std::filesystem::path& path) {
    std::ifstream stream{path, std::ios::binary | std::ios::ate};
    if (!stream) {
        throw std::runtime_error(std::format("Cannot open the shader {}", Paths::ToUtf8(path)));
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
VkShaderModule CreateShaderModule(const VkDevice device, const std::filesystem::path& spirvFile) {
    const std::vector<uint32_t> code{ReadSpirv(spirvFile)};
    const VkShaderModuleCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = code.size() * sizeof(uint32_t),
        .pCode = code.data(),
    };
    VkShaderModule module{};
    Check(vkCreateShaderModule(device, &info, nullptr, &module), "vkCreateShaderModule");
    return module;
}

struct VertexAttribute {
    VkFormat Format{};
    uint32_t Bytes{};
};

VertexAttribute ToVulkan(const GpuVertexFormat format) {
    switch (format) {
        case GpuVertexFormat::Float2:
            return {VK_FORMAT_R32G32_SFLOAT, 2 * sizeof(float)};
        case GpuVertexFormat::Float3:
            return {VK_FORMAT_R32G32B32_SFLOAT, 3 * sizeof(float)};
    }
    std::unreachable();
}

VkPipelineShaderStageCreateInfo ShaderStage(const VkShaderStageFlagBits stage, const VkShaderModule module) {
    return {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = stage, .module = module, .pName = "main"};
}

}

GpuPipeline::GpuPipeline(GpuDevice& device, const VkPipeline pipeline, const VkPipelineBindPoint bindPoint)
    : _device{&device}, _pipeline{pipeline}, _bindPoint{bindPoint} {}

GpuPipeline GpuPipeline::Compute(GpuDevice& device, const std::filesystem::path& spirvFile) {
    const VkShaderModule shader{CreateShaderModule(device.GetDevice(), spirvFile)};
    const VkComputePipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader, .pName = "main"},
        .layout = device.GetPipelineLayout(),
    };
    VkPipeline pipeline{};
    const VkResult result{vkCreateComputePipelines(device.GetDevice(), VK_NULL_HANDLE, 1, &info, nullptr, &pipeline)};
    vkDestroyShaderModule(device.GetDevice(), shader, nullptr);
    Check(result, std::format("vkCreateComputePipelines for {}", Paths::ToUtf8(spirvFile)));
    return GpuPipeline{device, pipeline, VK_PIPELINE_BIND_POINT_COMPUTE};
}

GpuPipeline GpuPipeline::Graphics(GpuDevice& device, const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile,
                                  const GpuGraphicsState& state) {
    const VkDevice vkDevice{device.GetDevice()};
    const VkShaderModule vertexShader{CreateShaderModule(vkDevice, vertexFile)};
    const VkShaderModule fragmentShader{CreateShaderModule(vkDevice, fragmentFile)};
    const std::array stages{ShaderStage(VK_SHADER_STAGE_VERTEX_BIT, vertexShader), ShaderStage(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader)};

    // Each buffer of vertices is one attribute: the buffer and the location have the same number.
    assert(state.VertexBuffers.size() <= VE::Gpu::MaxVertexBuffers);
    std::array<VkVertexInputBindingDescription, VE::Gpu::MaxVertexBuffers> vertexBindings{};
    std::array<VkVertexInputAttributeDescription, VE::Gpu::MaxVertexBuffers> vertexAttributes{};
    for (const auto [index, format] : std::views::enumerate(state.VertexBuffers)) {
        const auto number{static_cast<uint32_t>(index)};
        const VertexAttribute attribute{ToVulkan(format)};
        vertexBindings[number] = {.binding = number, .stride = attribute.Bytes, .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
        vertexAttributes[number] = {.location = number, .binding = number, .format = attribute.Format, .offset = 0};
    }
    const auto vertexBufferCount{static_cast<uint32_t>(state.VertexBuffers.size())};
    const VkPipelineVertexInputStateCreateInfo vertexInput{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = vertexBufferCount,
        .pVertexBindingDescriptions = vertexBindings.data(),
        .vertexAttributeDescriptionCount = vertexBufferCount,
        .pVertexAttributeDescriptions = vertexAttributes.data(),
    };
    const VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = state.Topology == GpuTopology::Lines ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    // One viewport and one scissor, whose values are set when drawing (dynamic state below).
    constexpr VkPipelineViewportStateCreateInfo viewport{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .scissorCount = 1,
    };
    // As the OpenGL of the engine: a front face is counter-clockwise.
    constexpr VkPipelineRasterizationStateCreateInfo rasterization{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_BACK_BIT,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.f,
    };
    constexpr VkPipelineMultisampleStateCreateInfo multisample{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    const bool hasDepth{state.DepthFormat.has_value()};
    const VkPipelineDepthStencilStateCreateInfo depthStencil{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = hasDepth ? VK_TRUE : VK_FALSE,
        .depthWriteEnable = hasDepth ? VK_TRUE : VK_FALSE,
        .depthCompareOp = VK_COMPARE_OP_LESS,
    };
    // No blending: what is drawn replaces what was there.
    const std::vector<VkPipelineColorBlendAttachmentState> blendAttachments(
        state.ColorFormats.size(), VkPipelineColorBlendAttachmentState{.blendEnable = VK_FALSE,
                                                                       .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                                                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT});
    const VkPipelineColorBlendStateCreateInfo blend{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = static_cast<uint32_t>(blendAttachments.size()),
        .pAttachments = blendAttachments.data(),
    };
    constexpr std::array dynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE};
    const VkPipelineDynamicStateCreateInfo dynamic{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data(),
    };
    const auto colorFormats{state.ColorFormats | std::views::transform([](const GpuFormat format) { return VE::Vulkan::ToVulkan(format); }) |
                            std::ranges::to<std::vector>()};
    const VkPipelineRenderingCreateInfo rendering{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = static_cast<uint32_t>(colorFormats.size()),
        .pColorAttachmentFormats = colorFormats.data(),
        .depthAttachmentFormat = hasDepth ? VE::Vulkan::ToVulkan(*state.DepthFormat) : VK_FORMAT_UNDEFINED,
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
        .pDepthStencilState = &depthStencil,
        .pColorBlendState = &blend,
        .pDynamicState = &dynamic,
        .layout = device.GetPipelineLayout(),
    };
    VkPipeline pipeline{};
    const VkResult result{vkCreateGraphicsPipelines(vkDevice, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline)};
    vkDestroyShaderModule(vkDevice, vertexShader, nullptr);
    vkDestroyShaderModule(vkDevice, fragmentShader, nullptr);
    Check(result, std::format("vkCreateGraphicsPipelines for {}", Paths::ToUtf8(vertexFile)));
    return GpuPipeline{device, pipeline, VK_PIPELINE_BIND_POINT_GRAPHICS};
}

GpuPipeline::~GpuPipeline() {
    _retire();
}

GpuPipeline::GpuPipeline(GpuPipeline&& other) noexcept
    : _device{std::exchange(other._device, nullptr)},
      _pipeline{std::exchange(other._pipeline, VK_NULL_HANDLE)},
      _bindPoint{other._bindPoint} {}

GpuPipeline& GpuPipeline::operator=(GpuPipeline&& other) noexcept {
    if (this != &other) {
        _retire();
        _device = std::exchange(other._device, nullptr);
        _pipeline = std::exchange(other._pipeline, VK_NULL_HANDLE);
        _bindPoint = other._bindPoint;
    }
    return *this;
}

#pragma region Getters

VkPipeline GpuPipeline::GetHandle() const {
    return _pipeline;
}

VkPipelineBindPoint GpuPipeline::GetBindPoint() const {
    return _bindPoint;
}

#pragma endregion

void GpuPipeline::_retire() {
    if (_pipeline != VK_NULL_HANDLE) {
        _device->GetCommands().Unbind(*this);
        // Commands that were recorded may still use it.
        _device->Retire([device = _device->GetDevice(), pipeline = _pipeline] { vkDestroyPipeline(device, pipeline, nullptr); });
        _pipeline = VK_NULL_HANDLE;
    }
}
