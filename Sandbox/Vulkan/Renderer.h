#pragma once

#include "Pipeline.h"

#include <vulkan/vulkan.h>

#include <cstdint>

class Context;
class Swapchain;

// Draws one frame at a time: records its commands in a command buffer, sends them to the queue and has the image shown. OpenGL has
// the driver do it as each gl call is made, and glfwSwapBuffers show the image (Core/Window.cpp:152).
class Renderer {
public:
    // The swapchain is only looked at to know the format of its images.
    Renderer(const Context& context, const Swapchain& swapchain);

    ~Renderer();

    Renderer(const Renderer&) = delete("owns the Vulkan objects");

    Renderer& operator=(const Renderer&) = delete("owns the Vulkan objects");

    Renderer(Renderer&&) = delete("owns the Vulkan objects");

    Renderer& operator=(Renderer&&) = delete("owns the Vulkan objects");

    // Draws a frame and has it shown. False when the swapchain no longer fits the window: make it again.
    [[nodiscard]] bool Draw(const Swapchain& swapchain);

private:
    void _record(const Swapchain& swapchain, uint32_t imageIndex);

    const Context& _context;

    Pipeline _pipeline;

    // Where the command buffer is allocated from, for one queue family.
    VkCommandPool _commandPool{};

    VkCommandBuffer _commandBuffer{};

    // Signalled when the swapchain has an image ready to draw on.
    VkSemaphore _imageAvailable{};

    // Signalled when the GPU is done with the last frame: until then the command buffer is not touched.
    VkFence _frameDone{};
};
