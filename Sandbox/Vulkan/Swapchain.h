#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

#include <vector>

// The images that are shown in the window, and a view of each. OpenGL has them in the default framebuffer of the window
// (glfwSwapBuffers, Core/Window.cpp); Vulkan has the program make them, and again when the window changes size.
class Swapchain {
public:
    // framebufferSize is the size of the window's framebuffer in pixels, not 0 in either direction.
    Swapchain(const Context& context, VkExtent2D framebufferSize);

    ~Swapchain();

    Swapchain(const Swapchain&) = delete("owns the Vulkan objects");

    Swapchain& operator=(const Swapchain&) = delete("owns the Vulkan objects");

    Swapchain(Swapchain&&) = delete("owns the Vulkan objects");

    Swapchain& operator=(Swapchain&&) = delete("owns the Vulkan objects");

    // Makes the images again for a window of another size. Waits for the GPU, which may use the old ones.
    void Recreate(VkExtent2D framebufferSize);

#pragma region Getters

    [[nodiscard]] VkSwapchainKHR GetHandle() const;

    [[nodiscard]] VkExtent2D GetExtent() const;

    [[nodiscard]] VkFormat GetFormat() const;

    [[nodiscard]] VkImage GetImage(uint32_t index) const;

    [[nodiscard]] VkImageView GetImageView(uint32_t index) const;

    // Signalled when the commands that draw on the image are done: what showing the image waits for. One for each image.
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
