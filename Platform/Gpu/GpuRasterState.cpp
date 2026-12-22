#include "GpuRasterState.h"

#include <vulkan/vulkan.h>

void GpuRasterState::SetViewport(const int32_t x, const int32_t y, const uint32_t width, const uint32_t height) {
    _viewport = VkRect2D{.offset = {x, y}, .extent = {width, height}};
    _isViewportPushed = false;
}

void GpuRasterState::ResetViewport() {
    _viewport.reset();
    _isViewportPushed = false;
}

void GpuRasterState::SetCullBackFaces(const bool cull) {
    _cullsBackFaces = cull;
    _isCullPushed = false;
}

#pragma region Recording

void GpuRasterState::Invalidate() {
    _isViewportPushed = false;
    _isCullPushed = false;
}

void GpuRasterState::Push(const VkCommandBuffer commandBuffer, const VkExtent2D targetSize) {
    if (!_isViewportPushed) {
        const VkRect2D area{_viewport.value_or(VkRect2D{.offset = {0, 0}, .extent = targetSize})};
        const int32_t bottom{static_cast<int32_t>(targetSize.height) - area.offset.y};
        // Vulkan has y down: a negative height, from the bottom, draws with y up.
        const VkViewport viewport{.x = static_cast<float>(area.offset.x),
                                  .y = static_cast<float>(bottom),
                                  .width = static_cast<float>(area.extent.width),
                                  .height = -static_cast<float>(area.extent.height),
                                  .minDepth = 0.f,
                                  .maxDepth = 1.f};
        const VkRect2D scissor{.offset = {area.offset.x, bottom - static_cast<int32_t>(area.extent.height)}, .extent = area.extent};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
        _isViewportPushed = true;
    }
    if (!_isCullPushed) {
        vkCmdSetCullMode(commandBuffer, _cullsBackFaces ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
        _isCullPushed = true;
    }
}

#pragma endregion
