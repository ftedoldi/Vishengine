#include "Renderer.h"

#include "Check.h"
#include "Context.h"
#include "Swapchain.h"

#include <cstdint>
#include <limits>

namespace {

constexpr uint64_t NoTimeout{std::numeric_limits<uint64_t>::max()};

// Moves a color image to another layout (how the GPU arranges its pixels for a use) between what must be finished and what can start.
// OpenGL does this by itself.
void Transition(const VkCommandBuffer commandBuffer, const VkImage image, VkImageMemoryBarrier2 barrier) {
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};

    const VkDependencyInfo dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

}

Renderer::Renderer(const Context& context, const Swapchain& swapchain) : _context{context}, _pipeline{context, swapchain.GetFormat()} {
    const VkDevice device{_context.GetDevice()};

    // Commands are recorded in command buffers, allocated from a pool of one queue family. They are reset and recorded each frame.
    const VkCommandPoolCreateInfo poolInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = _context.GetQueueFamily(),
    };
    Check(vkCreateCommandPool(device, &poolInfo, nullptr, &_commandPool), "vkCreateCommandPool");

    // A primary command buffer is the one that is sent to a queue.
    const VkCommandBufferAllocateInfo allocateInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = _commandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    const VkSemaphoreCreateInfo semaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    // Made signalled: the first frames have no earlier one to wait for.
    const VkFenceCreateInfo fenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    for (Frame& frame : _frames) {
        Check(vkAllocateCommandBuffers(device, &allocateInfo, &frame.commandBuffer), "vkAllocateCommandBuffers");
        Check(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &frame.imageAvailable), "vkCreateSemaphore");
        Check(vkCreateFence(device, &fenceInfo, nullptr, &frame.done), "vkCreateFence");
    }
}

Renderer::~Renderer() {
    const VkDevice device{_context.GetDevice()};
    // Nothing of a frame that may still run is destroyed under it. A constructor that threw leaves the rest to the end of the program.
    vkDeviceWaitIdle(device);
    for (const Frame& frame : _frames) {
        vkDestroyFence(device, frame.done, nullptr);
        vkDestroySemaphore(device, frame.imageAvailable, nullptr);
    }
    // Frees the command buffers allocated from it.
    vkDestroyCommandPool(device, _commandPool, nullptr);
}

bool Renderer::Draw(const Swapchain& swapchain) {
    const VkDevice device{_context.GetDevice()};
    const Frame& frame{_frames[_frameIndex]};

    // The CPU waits here only if the GPU is not done yet with the frame that used this slot, two frames ago.
    Check(vkWaitForFences(device, 1, &frame.done, VK_TRUE, NoTimeout), "vkWaitForFences");

    // Which image is free to draw on (the semaphore says when it is ready). A swapchain that does not fit the window any more gives
    // none; one that fits badly still does.
    uint32_t imageIndex{};
    const VkResult acquired{vkAcquireNextImageKHR(device, swapchain.GetHandle(), NoTimeout, frame.imageAvailable, VK_NULL_HANDLE, &imageIndex)};
    if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
        return false;
    }
    if (acquired != VK_SUBOPTIMAL_KHR) {
        Check(acquired, "vkAcquireNextImageKHR");
    }

    // Only now: a fence that is reset and never submitted would be waited for for ever.
    Check(vkResetFences(device, 1, &frame.done), "vkResetFences");
    _record(swapchain, imageIndex, frame);

    // The commands start when the image is ready, and signal the semaphore of the image when they are done.
    const VkSemaphoreSubmitInfo waitInfo{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = frame.imageAvailable,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
    };
    const VkCommandBufferSubmitInfo commandBufferInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = frame.commandBuffer,
    };
    const VkSemaphore renderFinished{swapchain.GetRenderFinishedSemaphore(imageIndex)};
    const VkSemaphoreSubmitInfo signalInfo{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = renderFinished,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
    };
    const VkSubmitInfo2 submitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &waitInfo,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &commandBufferInfo,
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signalInfo,
    };
    Check(vkQueueSubmit2(_context.GetQueue(), 1, &submitInfo, frame.done), "vkQueueSubmit2");
    // The frame is sent: the next call records the other slot.
    _frameIndex = (_frameIndex + 1) % FramesInFlight;

    // Show the image once the commands are done.
    const VkSwapchainKHR swapchainHandle{swapchain.GetHandle()};
    const VkPresentInfoKHR presentInfo{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &renderFinished,
        .swapchainCount = 1,
        .pSwapchains = &swapchainHandle,
        .pImageIndices = &imageIndex,
    };
    const VkResult presented{vkQueuePresentKHR(_context.GetQueue(), &presentInfo)};
    if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
        return false;
    }
    Check(presented, "vkQueuePresentKHR");
    return true;
}

void Renderer::_record(const Swapchain& swapchain, const uint32_t imageIndex, const Frame& frame) {
    const VkCommandBuffer commandBuffer{frame.commandBuffer};
    const VkImage image{swapchain.GetImage(imageIndex)};
    const VkExtent2D extent{swapchain.GetExtent()};

    Check(vkResetCommandBuffer(commandBuffer, 0), "vkResetCommandBuffer");
    const VkCommandBufferBeginInfo beginInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    Check(vkBeginCommandBuffer(commandBuffer, &beginInfo), "vkBeginCommandBuffer");

    // The image comes from the display with contents that do not matter: it becomes one that can be drawn on.
    Transition(commandBuffer, image,
               {
                   .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                   .srcAccessMask = VK_ACCESS_2_NONE,
                   .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                   .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                   .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                   .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
               });

    // The glClear of OpenGL: the image is cleared when drawing starts, and kept when it ends.
    const VkRenderingAttachmentInfo colorAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = swapchain.GetImageView(imageIndex),
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {.float32 = {0.05f, 0.05f, 0.08f, 1.0f}}},
    };
    const VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {.offset = {0, 0}, .extent = extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachment,
    };
    vkCmdBeginRendering(commandBuffer, &renderingInfo);

    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, _pipeline.GetHandle());

    // A negative height flips y: clip space has y up as in OpenGL, not down (Docs/Vulkan.md, Phase 0.2).
    const VkViewport viewport{
        .x = 0.0f,
        .y = static_cast<float>(extent.height),
        .width = static_cast<float>(extent.width),
        .height = -static_cast<float>(extent.height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
    const VkRect2D scissor{.offset = {0, 0}, .extent = extent};
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

    // glDrawArrays(GL_TRIANGLES, 0, 3).
    vkCmdDraw(commandBuffer, 3, 1, 0, 0);

    vkCmdEndRendering(commandBuffer);

    // The drawing is done: the image becomes one that can be shown.
    Transition(commandBuffer, image,
               {
                   .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                   .srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                   .dstStageMask = VK_PIPELINE_STAGE_2_NONE,
                   .dstAccessMask = VK_ACCESS_2_NONE,
                   .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                   .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
               });

    Check(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
}
