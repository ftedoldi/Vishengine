#pragma once

#include "Buffer.h"
#include "ComputePipeline.h"
#include "Context.h"
#include "GraphicsPipeline.h"
#include "Swapchain.h"

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>

/**
 * \brief Draws the frames and has them shown. The CPU can prepare a frame while the GPU draws the one before.
 */
class Renderer {
public:
    /**
     * \brief Prepares what the frames are drawn with. It throws when something cannot be made.
     * \param context The device to draw with. It outlives the renderer.
     * \param swapchain Where the frames are shown. Only the format of its images is read.
     */
    Renderer(const Context& context, const Swapchain& swapchain);

    ~Renderer();

    Renderer(const Renderer&) = delete("owns the Vulkan objects");

    Renderer& operator=(const Renderer&) = delete("owns the Vulkan objects");

    Renderer(Renderer&&) = delete("owns the Vulkan objects");

    Renderer& operator=(Renderer&&) = delete("owns the Vulkan objects");

    /**
     * \brief Draws the triangle and has it shown. It waits when the GPU is two frames behind.
     * \param swapchain The images of the window.
     * \param elapsedSeconds The time since the start, in seconds, which says how far the triangle has turned.
     * \return False when the images no longer fit the window: make the swapchain again.
     */
    [[nodiscard]] bool Draw(const Swapchain& swapchain, float elapsedSeconds);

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

    void _record(const Swapchain& swapchain, uint32_t imageIndex, const Frame& frame, float elapsedSeconds);

    // Gives the shaders of a pipeline the buffer of the corners, at the binding 0 that they name.
    void _pushCorners(VkCommandBuffer commandBuffer, VkPipelineBindPoint bindPoint, VkPipelineLayout layout) const;

    const Context& _context;

    // Says which resources the shaders of both pipelines read.
    VkDescriptorSetLayout _descriptorSetLayout{};

    GraphicsPipeline _graphicsPipeline;

    ComputePipeline _computePipeline;

    // The corners of the triangle: written by the compute shader, read by the vertex shader.
    Buffer _corners;

    // A function of an extension, asked for by name.
    PFN_vkCmdPushDescriptorSetKHR _pushDescriptorSet{};

    // Where the command buffers are allocated from, for one queue family.
    VkCommandPool _commandPool{};

    std::array<Frame, FramesInFlight> _frames{};

    // The frame that the next call of Draw records.
    uint32_t _frameIndex{};
};
