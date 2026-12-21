#pragma once

#include "Platform/GpuDevice.h"
#include "Platform/GpuImage.h"

#include <vulkan/vulkan_core.h>

#include <array>
#include <vector>

struct GLFWwindow;

// The images that are shown in a window, one after the other. A frame draws on one of them: GetImage() gives it, Present() sends the
// frame and shows it. OpenGL has them in the default framebuffer of the window (glfwSwapBuffers); Vulkan has the program make them, and
// again when the window changes size. See "Phase 2" in Docs/Vulkan.md.
class GpuSwapchain {
public:
    // The device must have been made to present (GpuDevice(true)), and outlives this.
    GpuSwapchain(GpuDevice& device, GLFWwindow* window, bool isVSyncOn);

    ~GpuSwapchain();

    GpuSwapchain(const GpuSwapchain&) = delete("owns the swapchain and the surface");

    GpuSwapchain& operator=(const GpuSwapchain&) = delete("owns the swapchain and the surface");

    GpuSwapchain(GpuSwapchain&&) = delete("owns the swapchain and the surface");

    GpuSwapchain& operator=(GpuSwapchain&&) = delete("owns the swapchain and the surface");

    // The image of this frame, the same until Present(): taken from the swapchain when it is first asked. Null when the window has no size,
    // as when it is minimized. Its contents are not known.
    [[nodiscard]] const GpuImage* GetImage();

    // Whether Present() waits for the display: glfwSwapInterval. Takes effect at the next image.
    void SetVSync(bool isOn);

    // Ends the frame: sends what was recorded, and shows the image if there is one.
    void Present();

    // The format of its images, the same for as long as it lives.
    [[nodiscard]] GpuFormat GetFormat() const;

    // The size of its images, in texels: the one of the window when they were last made.
    [[nodiscard]] uint32_t GetWidth() const;

    [[nodiscard]] uint32_t GetHeight() const;

private:
    // Makes the swapchain for the size that the window has, again if it exists. Does nothing, and returns false, while the window has no size.
    bool _create();

    void _destroyImages();

    GpuDevice& _device;

    GLFWwindow* _window{nullptr};

    VkSurfaceKHR _surface{};

    VkSwapchainKHR _swapchain{};

    // Chosen once: what draws on the window with pipelines of its own (the editor) made them for it.
    VkSurfaceFormatKHR _surfaceFormat{};

    GpuFormat _format{GpuFormat::BGRA8};

    VkExtent2D _extent{};

    bool _isVSyncOn{true};

    // The mode of the swapchain that exists is not the one wanted.
    bool _isStale{false};

    std::vector<VkImage> _handles{};

    std::vector<VkImageView> _views{};

    std::vector<GpuImage> _images{};

    // Signalled when the image of a frame can be written: one for each frame in flight.
    std::array<VkSemaphore, GpuDevice::FramesInFlight> _imageAvailable{};

    // Signalled when the commands that draw on an image are done: one for each image.
    std::vector<VkSemaphore> _renderFinished{};

    uint32_t _frameSlot{0};

    // The image of this frame, when it was taken.
    bool _hasImage{false};

    uint32_t _imageIndex{0};
};
