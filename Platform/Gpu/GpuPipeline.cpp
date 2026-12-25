#include "GpuPipeline.h"

#include "Platform/Gpu/GpuBindingLayout.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanCalls.h"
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
using VE::Vulkan::ToVulkan;
using VE::Vulkan::Unique;

#pragma region What every draw pipeline has

// One viewport and one scissor, whose values are set when drawing.
constexpr VkPipelineViewportStateCreateInfo OneViewport{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
    .viewportCount = 1,
    .scissorCount = 1,
};

constexpr VkPipelineRasterizationStateCreateInfo FilledTriangles{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
    .polygonMode = VK_POLYGON_MODE_FILL,
    .cullMode = VK_CULL_MODE_BACK_BIT,
    .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
    .lineWidth = 1.f,
};

// What is set by the commands, so that a pipeline does for every size, and for materials of one side and of two.
constexpr std::array DynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE};

constexpr VkPipelineDynamicStateCreateInfo SetByTheCommands{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
    .dynamicStateCount = static_cast<uint32_t>(DynamicStates.size()),
    .pDynamicStates = DynamicStates.data(),
};

// What is drawn replaces what was there.
constexpr VkPipelineColorBlendAttachmentState NoBlending{
    .blendEnable = VK_FALSE,
    .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
};

// What is drawn covers what was there as much as its alpha says. An opaque image stays opaque.
constexpr VkPipelineColorBlendAttachmentState AlphaBlending{
    .blendEnable = VK_TRUE,
    .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    .colorBlendOp = VK_BLEND_OP_ADD,
    .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    .alphaBlendOp = VK_BLEND_OP_ADD,
    .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
};

// What is drawn adds up, and the alpha becomes the product of what each leaves: 1 - alpha.
constexpr VkPipelineColorBlendAttachmentState Accumulation{
    .blendEnable = VK_TRUE,
    .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE,
    .colorBlendOp = VK_BLEND_OP_ADD,
    .srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    .alphaBlendOp = VK_BLEND_OP_ADD,
    .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
};

const VkPipelineColorBlendAttachmentState& Describe(const GpuBlending blending) {
    switch (blending) {
        case GpuBlending::None:
            return NoBlending;
        case GpuBlending::Alpha:
            return AlphaBlending;
        case GpuBlending::Accumulate:
            return Accumulation;
    }
    std::unreachable();
}

#pragma endregion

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
Unique<VkShaderModule> MakeShaderModule(const VkDevice device, const std::filesystem::path& spirvFile) {
    const std::vector<uint32_t> code{ReadSpirv(spirvFile)};
    const VkShaderModuleCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = code.size() * sizeof(uint32_t),
        .pCode = code.data(),
    };
    return VE::Vulkan::Create("vkCreateShaderModule", vkCreateShaderModule, device, info);
}

VkPipelineShaderStageCreateInfo ShaderStage(const VkShaderStageFlagBits stage, const VkShaderModule module) {
    return {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = stage, .module = module, .pName = "main"};
}

uint32_t BytesOf(const GpuVertexFormat format) {
    return (format == GpuVertexFormat::Float2 ? 2 : 3) * sizeof(float);
}

// The vertices as a pipeline reads them: each buffer is one attribute, and the buffer and the location have the same number.
struct VertexInput {
    std::array<VkVertexInputBindingDescription, VE::Gpu::MaxVertexBuffers> Buffers{};
    std::array<VkVertexInputAttributeDescription, VE::Gpu::MaxVertexBuffers> Attributes{};
    uint32_t Count{0};
};

VertexInput DescribeVertices(const std::vector<GpuVertexFormat>& formats) {
    assert(formats.size() <= VE::Gpu::MaxVertexBuffers);
    VertexInput input{};
    for (const GpuVertexFormat format : formats) {
        input.Buffers[input.Count] = {.binding = input.Count, .stride = BytesOf(format), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
        input.Attributes[input.Count] = {.location = input.Count, .binding = input.Count, .format = ToVulkan(format), .offset = 0};
        ++input.Count;
    }
    return input;
}

VkPipelineDepthStencilStateCreateInfo DescribeDepth(const GpuGraphicsState& state) {
    const bool hasDepth{state.DepthFormat.has_value()};
    return {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = hasDepth ? VK_TRUE : VK_FALSE,
        .depthWriteEnable = hasDepth && state.WritesDepth ? VK_TRUE : VK_FALSE,
        .depthCompareOp = ToVulkan(state.DepthTest),
    };
}

}

GpuPipeline::GpuPipeline(GpuDevice& device, const VkPipeline pipeline, const GpuPipelineKind kind)
    : _device{&device}, _pipeline{pipeline, {device.GetDevice()}}, _kind{kind} {}

GpuPipeline GpuPipeline::Compute(GpuDevice& device, const std::filesystem::path& spirvFile) {
    const auto shader{MakeShaderModule(device.GetDevice(), spirvFile)};
    const VkComputePipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = ShaderStage(VK_SHADER_STAGE_COMPUTE_BIT, shader.get()),
        .layout = device.GetBindingLayout().GetPipelineLayout(),
    };
    VkPipeline pipeline{};
    Check(vkCreateComputePipelines(device.GetDevice(), VK_NULL_HANDLE, 1, &info, nullptr, &pipeline),
          std::format("vkCreateComputePipelines for {}", Paths::ToUtf8(spirvFile)));
    return GpuPipeline{device, pipeline, GpuPipelineKind::Compute};
}

GpuPipeline GpuPipeline::Graphics(GpuDevice& device, const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile,
                                  const GpuGraphicsState& state) {
    const auto vertexShader{MakeShaderModule(device.GetDevice(), vertexFile)};
    const auto fragmentShader{MakeShaderModule(device.GetDevice(), fragmentFile)};
    const std::array stages{ShaderStage(VK_SHADER_STAGE_VERTEX_BIT, vertexShader.get()), ShaderStage(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader.get())};

    const VertexInput vertices{DescribeVertices(state.VertexBuffers)};
    const VkPipelineVertexInputStateCreateInfo vertexInput{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = vertices.Count,
        .pVertexBindingDescriptions = vertices.Buffers.data(),
        .vertexAttributeDescriptionCount = vertices.Count,
        .pVertexAttributeDescriptions = vertices.Attributes.data(),
    };
    const VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = ToVulkan(state.Topology),
    };
    const VkPipelineMultisampleStateCreateInfo samples{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = static_cast<VkSampleCountFlagBits>(state.Samples),
        .alphaToCoverageEnable = state.AlphaToCoverage ? VK_TRUE : VK_FALSE,
    };
    const VkPipelineDepthStencilStateCreateInfo depthStencil{DescribeDepth(state)};
    const std::vector blendAttachments(state.ColorFormats.size(), Describe(state.Blending));
    const VkPipelineColorBlendStateCreateInfo blend{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = static_cast<uint32_t>(blendAttachments.size()),
        .pAttachments = blendAttachments.data(),
    };
    // With dynamic rendering the pipeline is told the formats of the images it draws on, not a render pass.
    const auto colorFormats{state.ColorFormats | std::views::transform([](const GpuFormat format) { return ToVulkan(format); }) | std::ranges::to<std::vector>()};
    const VkPipelineRenderingCreateInfo rendering{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = static_cast<uint32_t>(colorFormats.size()),
        .pColorAttachmentFormats = colorFormats.data(),
        .depthAttachmentFormat = state.DepthFormat ? ToVulkan(*state.DepthFormat) : VK_FORMAT_UNDEFINED,
    };
    const VkGraphicsPipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = static_cast<uint32_t>(stages.size()),
        .pStages = stages.data(),
        .pVertexInputState = &vertexInput,
        .pInputAssemblyState = &inputAssembly,
        .pViewportState = &OneViewport,
        .pRasterizationState = &FilledTriangles,
        .pMultisampleState = &samples,
        .pDepthStencilState = &depthStencil,
        .pColorBlendState = &blend,
        .pDynamicState = &SetByTheCommands,
        .layout = device.GetBindingLayout().GetPipelineLayout(),
    };
    VkPipeline pipeline{};
    Check(vkCreateGraphicsPipelines(device.GetDevice(), VK_NULL_HANDLE, 1, &info, nullptr, &pipeline),
          std::format("vkCreateGraphicsPipelines for {}", Paths::ToUtf8(vertexFile)));
    return GpuPipeline{device, pipeline, GpuPipelineKind::Graphics};
}

GpuPipeline::~GpuPipeline() {
    _release();
}

GpuPipeline::GpuPipeline(GpuPipeline&& other) noexcept
    : _device{std::exchange(other._device, nullptr)}, _pipeline{std::move(other._pipeline)}, _kind{other._kind} {}

GpuPipeline& GpuPipeline::operator=(GpuPipeline&& other) noexcept {
    if (this != &other) {
        _release();
        _device = std::exchange(other._device, nullptr);
        _pipeline = std::move(other._pipeline);
        _kind = other._kind;
    }
    return *this;
}

#pragma region Getters

VkPipeline GpuPipeline::GetHandle() const {
    return _pipeline.get();
}

GpuPipelineKind GpuPipeline::GetKind() const {
    return _kind;
}

#pragma endregion

void GpuPipeline::_release() {
    if (_device != nullptr) {
        _device->GetCommands().Unbind(*this);
        _device->KeepUntilDone(std::move(_pipeline));
        _device = nullptr;
    }
}
