#include "Swapchain.h"

#include "Check.h"
#include "Context.h"
#include "Core/Log.h"

#include <vulkan/vk_enum_string_helper.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

// FIFO is the one mode every GPU has: what glfwSwapInterval(1) asks for (Core/Window.cpp:98).
constexpr VkPresentModeKHR PresentMode{VK_PRESENT_MODE_FIFO_KHR};

// UNORM, as the engine does no gamma work: an _SRGB format would convert on every write.
constexpr VkFormat PreferredFormat{VK_FORMAT_B8G8R8A8_UNORM};

// To draw on, and to copy to: the blit of Framebuffer::PresentToWindow (Platform/Framebuffer.cpp:125-127).
constexpr VkImageUsageFlags ImageUsage{VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};

VkSurfaceCapabilitiesKHR GetCapabilities(const VkPhysicalDevice physicalDevice, const VkSurfaceKHR surface) {
    VkSurfaceCapabilitiesKHR capabilities{};
    Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    return capabilities;
}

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

    Log::Info("Present modes:");
    for (const VkPresentModeKHR mode : modes) {
        Log::Info("  {}{}", string_VkPresentModeKHR(mode), mode == PresentMode ? " (used)" : "");
    }
}

// The window system either fixes the size of the images to the window's, or leaves it to us with the largest value in both directions.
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

VkSemaphore MakeSemaphore(const VkDevice device) {
    constexpr VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore semaphore{};
    Check(vkCreateSemaphore(device, &info, nullptr, &semaphore), "vkCreateSemaphore");
    return semaphore;
}

}

Swapchain::Swapchain(const Context& context, const VkExtent2D framebufferSize) : _context{context} {
    PrintPresentModes(_context.GetPhysicalDevice(), _context.GetSurface());
    _create(framebufferSize);
}

Swapchain::~Swapchain() {
    _destroyPerImageObjects();
    vkDestroySwapchainKHR(_context.GetDevice(), _swapchain, nullptr);
}

void Swapchain::Recreate(const VkExtent2D framebufferSize) {
    // A minimized window has no surface of any size, and no swapchain can have one of 0: it stays as it is until the window is back.
    const VkExtent2D surfaceExtent{GetCapabilities(_context.GetPhysicalDevice(), _context.GetSurface()).currentExtent};
    if (surfaceExtent.width == 0 || surfaceExtent.height == 0) {
        return;
    }

    // The GPU may still draw on the images that go. Waiting for all of it is the slow way: with frames in flight, a fence says when
    // an image is free.
    Check(vkDeviceWaitIdle(_context.GetDevice()), "vkDeviceWaitIdle");
    _destroyPerImageObjects();
    _create(framebufferSize);
}

#pragma region Getters

VkSwapchainKHR Swapchain::GetHandle() const {
    return _swapchain;
}

VkExtent2D Swapchain::GetExtent() const {
    return _extent;
}

VkFormat Swapchain::GetFormat() const {
    return _format;
}

VkImage Swapchain::GetImage(const uint32_t index) const {
    return _images[index];
}

VkImageView Swapchain::GetImageView(const uint32_t index) const {
    return _imageViews[index];
}

VkSemaphore Swapchain::GetRenderFinishedSemaphore(const uint32_t index) const {
    return _renderFinished[index];
}

#pragma endregion

void Swapchain::_create(const VkExtent2D framebufferSize) {
    const VkDevice device{_context.GetDevice()};
    const VkPhysicalDevice physicalDevice{_context.GetPhysicalDevice()};
    const VkSurfaceKHR surface{_context.GetSurface()};

    const VkSurfaceCapabilitiesKHR capabilities{GetCapabilities(physicalDevice, surface)};
    if ((capabilities.supportedUsageFlags & ImageUsage) != ImageUsage) {
        throw std::runtime_error("The images of the swapchain cannot be drawn on and copied to");
    }

    const VkSurfaceFormatKHR format{ChooseFormat(physicalDevice, surface)};
    const VkExtent2D extent{ChooseExtent(capabilities, framebufferSize)};

    // One more than the least, so that the program is not made to wait for the display. maxImageCount is 0 when there is no largest.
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
        // The swapchain that this one replaces (none the first time): the driver can reuse what it holds.
        .oldSwapchain = _swapchain,
    };

    VkSwapchainKHR swapchain{};
    Check(vkCreateSwapchainKHR(device, &info, nullptr, &swapchain), "vkCreateSwapchainKHR");
    // The old one was only handed over: it is destroyed by hand.
    if (_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device, _swapchain, nullptr);
    }
    _swapchain = swapchain;
    _extent = extent;
    _format = format.format;

    uint32_t actualCount{};
    Check(vkGetSwapchainImagesKHR(device, _swapchain, &actualCount, nullptr), "vkGetSwapchainImagesKHR");
    _images.resize(actualCount);
    Check(vkGetSwapchainImagesKHR(device, _swapchain, &actualCount, _images.data()), "vkGetSwapchainImagesKHR");

    for (const VkImage image : _images) {
        _imageViews.push_back(CreateImageView(device, image, format.format));
        _renderFinished.push_back(MakeSemaphore(device));
    }

    Log::Info("Swapchain {}x{}, {}, {}, {} images", _extent.width, _extent.height, string_VkFormat(format.format), string_VkPresentModeKHR(PresentMode),
              _images.size());
}

void Swapchain::_destroyPerImageObjects() {
    for (const VkImageView view : _imageViews) {
        vkDestroyImageView(_context.GetDevice(), view, nullptr);
    }
    _imageViews.clear();
    for (const VkSemaphore semaphore : _renderFinished) {
        vkDestroySemaphore(_context.GetDevice(), semaphore, nullptr);
    }
    _renderFinished.clear();
}
