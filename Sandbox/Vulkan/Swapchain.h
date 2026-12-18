#pragma once

#include <vulkan/vulkan.h>

#include <vector>

class Context;

// The images that are shown in the window one after the other, and a view of each. In OpenGL they are inside the default framebuffer
// of the window (shown by glfwSwapBuffers in Core/Window.cpp). Vulkan has the program make them, and make them again when the
// window changes size. See "Phase 0b" in Docs/Vulkan.md.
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

    [[nodiscard]] VkExtent2D GetExtent() const;

private:
    void _create(VkExtent2D framebufferSize);

    void _destroyImageViews();

    void _destroy();

    const Context& _context;

    VkSwapchainKHR _swapchain{};

    VkExtent2D _extent{};

    // Owned by the swapchain: not destroyed here.
    std::vector<VkImage> _images{};

    std::vector<VkImageView> _imageViews{};
};
