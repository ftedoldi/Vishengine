#pragma once

#include "Pipeline.h"

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>

class Context;
class Swapchain;

// Draws frames: records the commands of each in a command buffer, sends them to the queue and has the image shown. OpenGL has the
// driver do it as each gl call is made, and glfwSwapBuffers show the image (Core/Window.cpp:152). Two frames are in flight: the CPU
// records one while the GPU runs the other.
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
    // What the GPU reads and writes while a frame runs: each frame in flight has its own, so that recording the next frame does not
    // touch what the running one uses.
    struct Frame {
        VkCommandBuffer commandBuffer{};

        // Signalled when the swapchain has an image ready to draw on.
        VkSemaphore imageAvailable{};

        // Signalled when the GPU is done with the frame: until then nothing above is touched.
        VkFence done{};
    };

    static constexpr uint32_t FramesInFlight{2};

    void _record(const Swapchain& swapchain, uint32_t imageIndex, const Frame& frame);

    const Context& _context;

    Pipeline _pipeline;

    // Where the command buffers are allocated from, for one queue family.
    VkCommandPool _commandPool{};

    std::array<Frame, FramesInFlight> _frames{};

    // The frame that the next call of Draw records.
    uint32_t _frameIndex{};
};
