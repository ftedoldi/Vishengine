#include "Swapchain.h"

#include "Check.h"
#include "Context.h"

#include <vulkan/vk_enum_string_helper.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <print>
#include <stdexcept>
#include <vector>

namespace {

// FIFO is the one mode that every GPU has: an image waits its turn and is shown at the next refresh of the display. It is what
// glfwSwapInterval(1) asks for (Core/Window.cpp:98); SetVSync(false) there is IMMEDIATE here.
constexpr VkPresentModeKHR PresentMode{VK_PRESENT_MODE_FIFO_KHR};

// Written to the images and to the shader outputs, and shown, as they are: UNORM. The engine does no gamma work anywhere, as the
// default framebuffer of OpenGL does none unless GL_FRAMEBUFFER_SRGB is on, and it is not. An _SRGB format would convert on every write.
constexpr VkFormat PreferredFormat{VK_FORMAT_B8G8R8A8_UNORM};

// Written with commands that draw (COLOR_ATTACHMENT) and with the commands that copy (TRANSFER_DST): the engine draws its scene into a
// framebuffer of its own, and Framebuffer::PresentToWindow blits it onto the window (Platform/Framebuffer.cpp:125-127).
constexpr VkImageUsageFlags ImageUsage{VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};

VkSurfaceFormatKHR ChooseFormat(const VkPhysicalDevice physicalDevice, const VkSurfaceKHR surface) {
    uint32_t count{};
    Check(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, nullptr), "vkGetPhysicalDeviceSurfaceFormatsKHR");
    std::vector<VkSurfaceFormatKHR> formats(count);
    Check(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, formats.data()), "vkGetPhysicalDeviceSurfaceFormatsKHR");

    const auto preferred{std::ranges::find_if(formats, [](const VkSurfaceFormatKHR& format) {
        return format.format == PreferredFormat && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    })};
    return preferred != formats.end() ? *preferred : formats.front();
}

void PrintPresentModes(const VkPhysicalDevice physicalDevice, const VkSurfaceKHR surface) {
    uint32_t count{};
    Check(vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &count, nullptr), "vkGetPhysicalDeviceSurfacePresentModesKHR");
    std::vector<VkPresentModeKHR> modes(count);
    Check(vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &count, modes.data()), "vkGetPhysicalDeviceSurfacePresentModesKHR");

    std::println("Present modes:");
    for (const VkPresentModeKHR mode : modes) {
        std::println("  {}{}", string_VkPresentModeKHR(mode), mode == PresentMode ? " (used)" : "");
    }
}

// The window system may fix the size of the images to the one of the window, or leave it to the program: then it says so with the
// largest value in both directions.
VkExtent2D ChooseExtent(const VkSurfaceCapabilitiesKHR& capabilities, const VkExtent2D framebufferSize) {
    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        return capabilities.currentExtent;
    }
    return {
        std::clamp(framebufferSize.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
        std::clamp(framebufferSize.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height),
    };
}

VkImageView CreateImageView(const VkDevice device, const VkImage image, const VkFormat format) {
    // The components are left at 0, which is IDENTITY: each channel is read as it is.
    const VkImageViewCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1},
    };
    VkImageView view{};
    Check(vkCreateImageView(device, &info, nullptr, &view), "vkCreateImageView");
    return view;
}

}

Swapchain::Swapchain(const Context& context, const VkExtent2D framebufferSize) : _context{context} {
    try {
        PrintPresentModes(_context.GetPhysicalDevice(), _context.GetSurface());
        _create(framebufferSize);
    } catch (...) {
        // The destructor does not run for a constructor that throws.
        _destroy();
        throw;
    }
}

Swapchain::~Swapchain() {
    _destroy();
}

void Swapchain::Recreate(const VkExtent2D framebufferSize) {
    // The GPU may still be drawing on the images that go. Nothing is submitted yet, so this is only a habit; when frames are in
    // flight, a fence per frame says when an image is free, and waiting for everything becomes the slow way to do it.
    Check(vkDeviceWaitIdle(_context.GetDevice()), "vkDeviceWaitIdle");
    _destroyImageViews();
    _create(framebufferSize);
}

VkExtent2D Swapchain::GetExtent() const {
    return _extent;
}

void Swapchain::_create(const VkExtent2D framebufferSize) {
    const VkDevice device{_context.GetDevice()};
    const VkPhysicalDevice physicalDevice{_context.GetPhysicalDevice()};
    const VkSurfaceKHR surface{_context.GetSurface()};

    VkSurfaceCapabilitiesKHR capabilities{};
    Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    if ((capabilities.supportedUsageFlags & ImageUsage) != ImageUsage) {
        throw std::runtime_error("The images of the swapchain cannot be drawn on and copied to");
    }

    const VkSurfaceFormatKHR format{ChooseFormat(physicalDevice, surface)};
    const VkExtent2D extent{ChooseExtent(capabilities, framebufferSize)};

    // One more than the least, so that the program is not made to wait for the display to give an image back. maxImageCount is 0
    // when there is no largest number.
    uint32_t imageCount{capabilities.minImageCount + 1};
    if (capabilities.maxImageCount > 0) {
        imageCount = std::min(imageCount, capabilities.maxImageCount);
    }

    const VkSwapchainCreateInfoKHR info{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = surface,
        .minImageCount = imageCount,
        .imageFormat = format.format,
        .imageColorSpace = format.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = ImageUsage,
        // One queue family uses the images: no ownership to hand over.
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = capabilities.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = PresentMode,
        // Pixels hidden by another window need not be drawn.
        .clipped = VK_TRUE,
        // The swapchain that this one replaces, none the first time: the driver can reuse what it holds.
        .oldSwapchain = _swapchain,
    };

    VkSwapchainKHR swapchain{};
    Check(vkCreateSwapchainKHR(device, &info, nullptr, &swapchain), "vkCreateSwapchainKHR");
    // A swapchain that was handed over as the old one still exists, and is destroyed by hand.
    if (_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device, _swapchain, nullptr);
    }
    _swapchain = swapchain;
    _extent = extent;

    uint32_t actualCount{};
    Check(vkGetSwapchainImagesKHR(device, _swapchain, &actualCount, nullptr), "vkGetSwapchainImagesKHR");
    _images.resize(actualCount);
    Check(vkGetSwapchainImagesKHR(device, _swapchain, &actualCount, _images.data()), "vkGetSwapchainImagesKHR");

    for (const VkImage image : _images) {
        _imageViews.push_back(CreateImageView(device, image, format.format));
    }

    std::println("Swapchain {}x{}, {}, {}, {} images", _extent.width, _extent.height, string_VkFormat(format.format),
                 string_VkPresentModeKHR(PresentMode), _images.size());
}

void Swapchain::_destroyImageViews() {
    for (const VkImageView view : _imageViews) {
        vkDestroyImageView(_context.GetDevice(), view, nullptr);
    }
    _imageViews.clear();
}

void Swapchain::_destroy() {
    _destroyImageViews();
    if (_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(_context.GetDevice(), _swapchain, nullptr);
    }
}
