#include "GpuPipelineState.h"

#include "Platform/Gpu/GpuBindingLayout.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cassert>
#include <utility>

#pragma region Use

void GpuPipelineState::Use(const GpuPipeline& pipeline) {
    _pipelines[std::to_underlying(pipeline.GetKind())] = pipeline.GetHandle();
}

void GpuPipelineState::Unbind(const GpuPipeline& pipeline) {
    // The command buffer may keep it bound: it is not destroyed before the commands recorded with it are done.
    std::ranges::replace(_pipelines, pipeline.GetHandle(), VkPipeline{});
}

void GpuPipelineState::SetPushConstants(const std::span<const std::byte> bytes) {
    assert(bytes.size() % 4 == 0 && bytes.size() <= _constants.size());
    std::ranges::copy(bytes, _constants.begin());
    _constantBytes = bytes.size();
    _areConstantsPushed = false;
}

bool GpuPipelineState::HasPipeline(const GpuPipelineKind kind) const {
    return _pipelines[std::to_underlying(kind)] != VK_NULL_HANDLE;
}

#pragma endregion

#pragma region Recording

void GpuPipelineState::Invalidate() {
    _pushedPipelines.fill(VK_NULL_HANDLE);
    _areConstantsPushed = false;
}

void GpuPipelineState::Push(const VkCommandBuffer commandBuffer, const GpuBindingLayout& layout, const GpuPipelineKind kind) {
    const VkPipeline pipeline{_pipelines[std::to_underlying(kind)]};
    if (VkPipeline& pushed{_pushedPipelines[std::to_underlying(kind)]}; pushed != pipeline) {
        vkCmdBindPipeline(commandBuffer, VE::Vulkan::ToVulkan(kind), pipeline);
        pushed = pipeline;
    }
    if (!_areConstantsPushed && _constantBytes > 0) {
        layout.PushConstants(commandBuffer, std::span{_constants}.first(_constantBytes));
        _areConstantsPushed = true;
    }
}

#pragma endregion
