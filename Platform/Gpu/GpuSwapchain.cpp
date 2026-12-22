#include "GpuSwapchain.h"

#include "Core/Log.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/VulkanCheck.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

using VE::Vulkan::Check;

// The images are not read as sampled or copied from: they are drawn on and copied to.
constexpr VkImageUsageFlags ImageUsage{VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};

// The formats that a window is drawn in, the first that it has. UNORM: the engine does no gamma work, and an _SRGB format would
// convert on every write.
constexpr std::array WindowFormats{GpuFormat::BGRA8, GpuFormat::RGBA8};

struct ChosenFormat {
    VkSurfaceFormatKHR Surface{};
    GpuFormat Format{};
};

VkSemaphore MakeSemaphore(const VkDevice device) {
    constexpr VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore semaphore{};
    Check(vkCreateSemaphore(device, &info, nullptr, &semaphore), "vkCreateSemaphore");
    return semaphore;
}

ChosenFormat ChooseFormat(const VkPhysicalDevice physicalDevice, const VkSurfaceKHR surface) {
    uint32_t count{};
    Check(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, nullptr), "vkGetPhysicalDeviceSurfaceFormatsKHR");
    std::vector<VkSurfaceFormatKHR> formats(count);
    Check(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, formats.data()), "vkGetPhysicalDeviceSurfaceFormatsKHR");
    for (const GpuFormat wanted : WindowFormats) {
        const auto found{std::ranges::find_if(formats, [wanted](const VkSurfaceFormatKHR& format) {
            return format.format == VE::Vulkan::ToVulkan(wanted) && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        })};
        if (found != formats.end()) {
            return {.Surface = *found, .Format = wanted};
        }
    }
    throw std::runtime_error("The window has no format of 8 bits a channel that the engine draws in");
}

// FIFO waits for the display: glfwSwapInterval(1), and every GPU has it. Without that, the image is shown at once if the GPU can.
VkPresentModeKHR ChoosePresentMode(const VkPhysicalDevice physicalDevice, const VkSurfaceKHR surface, const bool isVSyncOn) {
    if (isVSyncOn) {
        return VK_PRESENT_MODE_FIFO_KHR;
    }
    uint32_t count{};
    Check(vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &count, nullptr), "vkGetPhysicalDeviceSurfacePresentModesKHR");
    std::vector<VkPresentModeKHR> modes(count);
    Check(vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &count, modes.data()), "vkGetPhysicalDeviceSurfacePresentModesKHR");
    return std::ranges::contains(modes, VK_PRESENT_MODE_IMMEDIATE_KHR) ? VK_PRESENT_MODE_IMMEDIATE_KHR : VK_PRESENT_MODE_FIFO_KHR;
}

}

GpuSwapchain::GpuSwapchain(GpuDevice& device, GLFWwindow* const window, const bool isVSyncOn) : _device{device}, _window{window}, _isVSyncOn{isVSyncOn} {
    Check(glfwCreateWindowSurface(_device.GetInstance(), _window, nullptr, &_surface), "glfwCreateWindowSurface");
    for (auto& semaphore : _imageAvailable) {
        semaphore = MakeSemaphore(_device.GetDevice());
    }
    const ChosenFormat chosen{ChooseFormat(_device.GetPhysicalDevice(), _surface)};
    _surfaceFormat = chosen.Surface;
    _format = chosen.Format;
    _create();
}

GpuSwapchain::~GpuSwapchain() {
    _device.WaitIdle();
    _destroyImages();
    if (_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(_device.GetDevice(), _swapchain, nullptr);
    }
    for (const auto semaphore : _renderFinished) {
        vkDestroySemaphore(_device.GetDevice(), semaphore, nullptr);
    }
    for (const auto semaphore : _imageAvailable) {
        vkDestroySemaphore(_device.GetDevice(), semaphore, nullptr);
    }
    vkDestroySurfaceKHR(_device.GetInstance(), _surface, nullptr);
}

const GpuImage* GpuSwapchain::GetImage() {
    if (_hasImage) {
        return &_images[_imageIndex];
    }
    // Made again when the window changes size, or when the mode is not the wanted one.
    for (int attempt{0}; attempt < 3; ++attempt) {
        if (_swapchain == VK_NULL_HANDLE || _isStale) {
            if (!_create()) {
                return nullptr;
            }
        }
        const VkResult acquired{vkAcquireNextImageKHR(_device.GetDevice(), _swapchain, std::numeric_limits<uint64_t>::max(), _imageAvailable[_frameSlot],
                                                      VK_NULL_HANDLE, &_imageIndex)};
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
            _isStale = true;
            continue;
        }
        if (acquired == VK_SUBOPTIMAL_KHR) {
            // It gives an image all the same: the next one is of the new size.
            _isStale = true;
        } else {
            Check(acquired, "vkAcquireNextImageKHR");
        }
        _hasImage = true;
        // Whatever is sent next waits for the image: the frame, or a read that waits for the GPU before the frame ends.
        _device.WaitForImage(_imageAvailable[_frameSlot]);
        // What the image holds does not matter: the first thing done with it makes it what it needs.
        _device.GetCommands().Discard(_images[_imageIndex]);
        return &_images[_imageIndex];
    }
    return nullptr;
}

void GpuSwapchain::SetVSync(const bool isOn) {
    if (isOn != _isVSyncOn) {
        _isVSyncOn = isOn;
        _isStale = true;
    }
}

void GpuSwapchain::Present() {
    if (!_hasImage) {
        _device.EndFrame();
        return;
    }
    _device.GetCommands().PrepareToPresent(_images[_imageIndex]);
    const VkSemaphore renderFinished{_renderFinished[_imageIndex]};
    _device.EndFrame(renderFinished);

    const VkPresentInfoKHR info{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &renderFinished,
        .swapchainCount = 1,
        .pSwapchains = &_swapchain,
        .pImageIndices = &_imageIndex,
    };
    const VkResult presented{vkQueuePresentKHR(_device.GetQueue(), &info)};
    if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
        _isStale = true;
    } else {
        Check(presented, "vkQueuePresentKHR");
    }
    _frameSlot = (_frameSlot + 1) % VE::Gpu::FramesInFlight;
    _hasImage = false;
}

GpuFormat GpuSwapchain::GetFormat() const {
    return _format;
}

uint32_t GpuSwapchain::GetWidth() const {
    return _extent.width;
}

uint32_t GpuSwapchain::GetHeight() const {
    return _extent.height;
}

bool GpuSwapchain::_create() {
    int width{};
    int height{};
    glfwGetFramebufferSize(_window, &width, &height);
    if (width <= 0 || height <= 0) {
        return false;
    }
    const VkPhysicalDevice physicalDevice{_device.GetPhysicalDevice()};
    VkSurfaceCapabilitiesKHR capabilities{};
    Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, _surface, &capabilities), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    // A minimized window has a surface of no size, and no swapchain can have that size.
    if (capabilities.currentExtent.width == 0 || capabilities.currentExtent.height == 0) {
        return false;
    }
    if ((capabilities.supportedUsageFlags & ImageUsage) != ImageUsage) {
        throw std::runtime_error("The images of the window cannot be drawn on and copied to, as the engine does");
    }
    const VkExtent2D extent{capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()
                                ? capabilities.currentExtent
                                : VkExtent2D{std::clamp(static_cast<uint32_t>(width), capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
                                             std::clamp(static_cast<uint32_t>(height), capabilities.minImageExtent.height, capabilities.maxImageExtent.height)}};
    uint32_t imageCount{capabilities.minImageCount + 1};
    if (capabilities.maxImageCount > 0) {
        imageCount = std::min(imageCount, capabilities.maxImageCount);
    }

    // The images that go are used by the frames in flight, and by the display, until the GPU is done with them.
    _device.WaitIdle();
    const VkSwapchainCreateInfoKHR info{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = _surface,
        .minImageCount = imageCount,
        .imageFormat = _surfaceFormat.format,
        .imageColorSpace = _surfaceFormat.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = ImageUsage,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = capabilities.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = ChoosePresentMode(physicalDevice, _surface, _isVSyncOn),
        .clipped = VK_TRUE,
        .oldSwapchain = _swapchain,
    };
    VkSwapchainKHR swapchain{};
    Check(vkCreateSwapchainKHR(_device.GetDevice(), &info, nullptr, &swapchain), "vkCreateSwapchainKHR");
    _destroyImages();
    if (_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(_device.GetDevice(), _swapchain, nullptr);
    }
    _swapchain = swapchain;
    _extent = extent;
    _isStale = false;
    _hasImage = false;

    uint32_t actualCount{};
    Check(vkGetSwapchainImagesKHR(_device.GetDevice(), _swapchain, &actualCount, nullptr), "vkGetSwapchainImagesKHR");
    _handles.resize(actualCount);
    Check(vkGetSwapchainImagesKHR(_device.GetDevice(), _swapchain, &actualCount, _handles.data()), "vkGetSwapchainImagesKHR");
    for (const VkImage handle : _handles) {
        const VkImageViewCreateInfo viewInfo{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = handle,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = _surfaceFormat.format,
            .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1},
        };
        VkImageView view{};
        Check(vkCreateImageView(_device.GetDevice(), &viewInfo, nullptr, &view), "vkCreateImageView");
        _views.push_back(view);
        _images.push_back(GpuImage::Wrap(_device, handle, view, _format, _extent.width, _extent.height));
    }
    // One for each image, kept when the swapchain is made again: showing an image may still be waiting for its own.
    while (_renderFinished.size() < _handles.size()) {
        _renderFinished.push_back(MakeSemaphore(_device.GetDevice()));
    }
    Log::Info("Swapchain {}x{}, {} images, {}", _extent.width, _extent.height, actualCount, _isVSyncOn ? "with vsync" : "without vsync");
    return true;
}

void GpuSwapchain::_destroyImages() {
    // The GPU was waited for.
    auto& commands{_device.GetCommands()};
    for (const GpuImage& image : _images) {
        commands.Unbind(image);
        commands.Discard(image);
    }
    for (const VkImageView view : _views) {
        vkDestroyImageView(_device.GetDevice(), view, nullptr);
    }
    _handles.clear();
    _views.clear();
    _images.clear();
}
