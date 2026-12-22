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

/**
 * \brief Whether showing an image waits for the display. A GPU that cannot do without waiting waits all the same.
 */
enum class GpuVSync : uint8_t {
    Off,
    On,
};

/**
 * \brief The images that are shown in a window. Every frame gets one of them, and shows it when it ends. See "Phase 2"
 *  in Docs/Vulkan.md.
 */
class GpuSwapchain {
public:
    /**
     * \brief Makes the images of a window. Throws when the engine cannot draw on them.
     * \param device The GPU device, which can show images in a window. It outlives the swapchain.
     * \param window The window that the images are shown in. It outlives the swapchain.
     * \param vsync Whether showing an image waits for the display.
     */
    GpuSwapchain(GpuDevice& device, GLFWwindow* window, GpuVSync vsync);

    ~GpuSwapchain();

    GpuSwapchain(const GpuSwapchain&) = delete("owns the swapchain and the surface");

    GpuSwapchain& operator=(const GpuSwapchain&) = delete("owns the swapchain and the surface");

    GpuSwapchain(GpuSwapchain&&) = delete("owns the swapchain and the surface");

    GpuSwapchain& operator=(GpuSwapchain&&) = delete("owns the swapchain and the surface");

    /**
     * \brief Gives the image of this frame, the same until it is shown. What it holds is undefined. It may wait for
     *  the display.
     * \return The image, null when there is none to draw on, as while the window is minimized.
     */
    [[nodiscard]] const GpuImage* GetImage();

    /**
     * \brief Ends the frame: sends what was recorded, and shows the image if there is one.
     */
    void Present();

    /**
     * \brief Chooses whether showing an image waits for the display, from the next image on.
     * \param vsync Whether it waits.
     */
    void SetVSync(GpuVSync vsync);

#pragma region Getters

    /**
     * \brief Tells what the texels of the images hold.
     * \return The format, the same for as long as the swapchain lives.
     */
    [[nodiscard]] GpuFormat GetFormat() const;

    /**
     * \brief Tells how wide the images are.
     * \return The width that the window had when they were last made, in texels. 0 while there are none.
     */
    [[nodiscard]] uint32_t GetWidth() const;

    /**
     * \brief Tells how high the images are.
     * \return The height that the window had when they were last made, in texels. 0 while there are none.
     */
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
