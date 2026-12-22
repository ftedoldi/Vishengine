#pragma once

#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <GLFW/glfw3.h>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

/// @brief Whether showing an image waits for the display.
enum class GpuVSync : uint8_t {
    Off,
    On,
};

/// @brief The images that are shown in a window: GetImage() gives the one of this frame, Present() sends the frame and shows it.
/// @see "Phase 2" in Docs/Vulkan.md.
class GpuSwapchain {
public:
    /// @pre The device was made with GpuPresentation::Window.
    GpuSwapchain(GpuDevice& device, GLFWwindow* window, GpuVSync vsync);

    ~GpuSwapchain();

    GpuSwapchain(const GpuSwapchain&) = delete("owns the swapchain and the surface");

    GpuSwapchain& operator=(const GpuSwapchain&) = delete("owns the swapchain and the surface");

    GpuSwapchain(GpuSwapchain&&) = delete("owns the swapchain and the surface");

    GpuSwapchain& operator=(GpuSwapchain&&) = delete("owns the swapchain and the surface");

    /// @brief The image of this frame, the same until Present(). It holds nothing known.
    /// @return Null while the window has no size, as when it is minimized.
    [[nodiscard]] const GpuImage* GetImage();

    /// @brief Ends the frame: sends what was recorded, and shows the image if there is one.
    void Present();

    /// @brief Takes effect at the next image.
    void SetVSync(GpuVSync vsync);

#pragma region Getters

    /// @brief The format of its images, the same for as long as it lives.
    [[nodiscard]] GpuFormat GetFormat() const;

    /// @brief The size of its images, in texels: the one of the window when they were last made.
    [[nodiscard]] uint32_t GetWidth() const;

    [[nodiscard]] uint32_t GetHeight() const;

#pragma endregion

private:
    // Makes the swapchain for the size that the window has, again if it exists. False, and nothing is done, while the window has no size.
    bool _create();

    void _wrapImages(uint32_t width, uint32_t height);

    // Takes the next image. False when the swapchain is not good for the window any more, and has to be made again.
    bool _acquireImage();

    GpuDevice& _device;

    GLFWwindow* _window{nullptr};

    VE::Vulkan::Unique<VkSurfaceKHR, VE::Vulkan::InstanceDeleter> _surface{};

    // Chosen once: what draws on the window with pipelines of its own (the editor) made them for it.
    GpuFormat _format{GpuFormat::BGRA8};

    GpuVSync _vsync{GpuVSync::On};

    // The swapchain that exists has not the size of the window, or not the wanted vsync.
    bool _isStale{false};

    // Signalled when the image of a frame can be written: one for each frame in flight.
    std::array<VE::Vulkan::Unique<VkSemaphore>, VE::Gpu::FramesInFlight> _imageAvailable{};

    // Signalled when the commands that draw on an image are done: one for each image, kept for as long as the swapchain lives.
    std::vector<VE::Vulkan::Unique<VkSemaphore>> _renderFinished{};

    VE::Vulkan::Unique<VkSwapchainKHR> _swapchain{};

    std::vector<GpuImage> _images{};

    uint32_t _frameSlot{0};

    // The place in _images of the image of this frame, when it was taken.
    std::optional<uint32_t> _imageIndex{};
};
