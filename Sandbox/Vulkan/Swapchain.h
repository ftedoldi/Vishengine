#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

#include <vector>

/**
 * \brief The images that are shown in the window.
 */
class Swapchain {
public:
    /**
     * \brief Makes the images for a window. It throws when the window cannot be drawn on.
     * \param context The device and the surface of the window. It outlives the swapchain.
     * \param framebufferSize The size of the framebuffer of the window, in pixels. No side is 0.
     */
    Swapchain(const Context& context, VkExtent2D framebufferSize);

    ~Swapchain();

    Swapchain(const Swapchain&) = delete("owns the Vulkan objects");

    Swapchain& operator=(const Swapchain&) = delete("owns the Vulkan objects");

    Swapchain(Swapchain&&) = delete("owns the Vulkan objects");

    Swapchain& operator=(Swapchain&&) = delete("owns the Vulkan objects");

    /**
     * \brief Makes the images again for a window of another size. It waits for the GPU.
     * \param framebufferSize The size of the framebuffer of the window, in pixels. No side is 0.
     */
    void Recreate(VkExtent2D framebufferSize);

#pragma region Getters

    /**
     * \brief Gives the Vulkan swapchain.
     * \return The handle. It is valid until the images are made again.
     */
    [[nodiscard]] VkSwapchainKHR GetHandle() const;

    /**
     * \brief Tells how large the images are.
     * \return The size, in pixels.
     */
    [[nodiscard]] VkExtent2D GetExtent() const;

    /**
     * \brief Tells the format of the images.
     * \return The format.
     */
    [[nodiscard]] VkFormat GetFormat() const;

    /**
     * \brief Gives an image.
     * \param index The index of the image.
     * \return The image. It is valid until the images are made again.
     */
    [[nodiscard]] VkImage GetImage(uint32_t index) const;

    /**
     * \brief Gives the view that an image is drawn on through.
     * \param index The index of the image.
     * \return The view. It is valid until the images are made again.
     */
    [[nodiscard]] VkImageView GetImageView(uint32_t index) const;

    /**
     * \brief Gives the semaphore that showing an image waits for, signaled when what is drawn on the image is done.
     * \param index The index of the image.
     * \return The semaphore. It is valid until the images are made again.
     */
    [[nodiscard]] VkSemaphore GetRenderFinishedSemaphore(uint32_t index) const;

#pragma endregion

private:
    void _create(VkExtent2D framebufferSize);

    void _destroyPerImageObjects();

    const Context& _context;

    VkSwapchainKHR _swapchain{};

    VkExtent2D _extent{};

    VkFormat _format{};

    // Owned by the swapchain: not destroyed here.
    std::vector<VkImage> _images{};

    std::vector<VkImageView> _imageViews{};

    std::vector<VkSemaphore> _renderFinished{};
};
