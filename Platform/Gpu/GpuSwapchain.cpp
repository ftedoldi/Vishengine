#include "GpuSwapchain.h"

#include "Core/Log.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanCalls.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

using VE::Vulkan::Check;
using VE::Vulkan::Enumerate;
using VE::Vulkan::Unique;

constexpr uint64_t NoTimeout{std::numeric_limits<uint64_t>::max()};

// The images are drawn on and copied to. Not copied from: a window may not allow it.
constexpr VkImageUsageFlags ImageUsage{VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};

// The formats that a window is drawn in, the first that it has. UNORM: the engine does no gamma work, and an _SRGB format would
// convert on every write.
constexpr std::array WindowFormats{GpuFormat::BGRA8, GpuFormat::RGBA8};

constexpr VkColorSpaceKHR WindowColorSpace{VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};

// How many times an image is asked for in a frame while the window changes size.
constexpr int MaxAttempts{3};

Unique<VkSurfaceKHR, VE::Vulkan::InstanceDeleter> MakeSurface(const VkInstance instance, GLFWwindow* const window) {
    VkSurfaceKHR surface{};
    Check(glfwCreateWindowSurface(instance, window, nullptr, &surface), "glfwCreateWindowSurface");
    return Unique<VkSurfaceKHR, VE::Vulkan::InstanceDeleter>{surface, {instance}};
}

Unique<VkSemaphore> MakeSemaphore(const VkDevice device) {
    constexpr VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    return VE::Vulkan::Create("vkCreateSemaphore", vkCreateSemaphore, device, info);
}

GpuFormat ChooseFormat(const VkPhysicalDevice physicalDevice, const VkSurfaceKHR surface) {
    const auto formats{Enumerate<VkSurfaceFormatKHR>("vkGetPhysicalDeviceSurfaceFormatsKHR", vkGetPhysicalDeviceSurfaceFormatsKHR, physicalDevice, surface)};
    const auto isThere{[&formats](const GpuFormat wanted) {
        return std::ranges::any_of(formats, [vulkanFormat = VE::Vulkan::ToVulkan(wanted)](const VkSurfaceFormatKHR& format) {
            return format.format == vulkanFormat && format.colorSpace == WindowColorSpace;
        });
    }};
    const auto found{std::ranges::find_if(WindowFormats, isThere)};
    if (found == WindowFormats.end()) {
        throw std::runtime_error("The window has no format of 8 bits a channel that the engine draws in");
    }
    return *found;
}

// FIFO waits for the display, and every GPU has it. Without vsync the image is shown at once, if the GPU can.
VkPresentModeKHR ChoosePresentMode(const VkPhysicalDevice physicalDevice, const VkSurfaceKHR surface, const GpuVSync vsync) {
    if (vsync == GpuVSync::On) {
        return VK_PRESENT_MODE_FIFO_KHR;
    }
    const auto modes{
        Enumerate<VkPresentModeKHR>("vkGetPhysicalDeviceSurfacePresentModesKHR", vkGetPhysicalDeviceSurfacePresentModesKHR, physicalDevice, surface)};
    return std::ranges::contains(modes, VK_PRESENT_MODE_IMMEDIATE_KHR) ? VK_PRESENT_MODE_IMMEDIATE_KHR : VK_PRESENT_MODE_FIFO_KHR;
}

// The size that the images of a window have. None while it has no size: a minimized window has a surface of 0 by 0.
std::optional<VkExtent2D> ChooseExtent(GLFWwindow* const window, const VkSurfaceCapabilitiesKHR& capabilities) {
    int width{};
    int height{};
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0 || capabilities.currentExtent.width == 0 || capabilities.currentExtent.height == 0) {
        return std::nullopt;
    }
    // The largest number: the surface takes the size that it is given.
    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        return capabilities.currentExtent;
    }
    return VkExtent2D{std::clamp(static_cast<uint32_t>(width), capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
                      std::clamp(static_cast<uint32_t>(height), capabilities.minImageExtent.height, capabilities.maxImageExtent.height)};
}

// One more than the least, so that there is one to draw on while the others are shown. A largest number of 0 is no limit.
uint32_t ChooseImageCount(const VkSurfaceCapabilitiesKHR& capabilities) {
    const uint32_t wanted{capabilities.minImageCount + 1};
    return capabilities.maxImageCount > 0 ? std::min(wanted, capabilities.maxImageCount) : wanted;
}

}

GpuSwapchain::GpuSwapchain(GpuDevice& device, GLFWwindow* const window, const GpuVSync vsync)
    : _device{device}, _window{window}, _surface{MakeSurface(device.GetInstance(), window)}, _format{ChooseFormat(device.GetPhysicalDevice(), _surface.get())}, _vsync{vsync} {
    std::ranges::generate(_imageAvailable, [&device] { return MakeSemaphore(device.GetDevice()); });
    _create();
}

GpuSwapchain::~GpuSwapchain() {
    // The images are let go first: their views are destroyed when the GPU is waited for.
    _images.clear();
    _device.WaitIdle();
}

const GpuImage* GpuSwapchain::GetImage() {
    for (int attempt{0}; !_imageIndex && attempt < MaxAttempts; ++attempt) {
        if ((_swapchain == nullptr || _isStale) && !_create()) {
            return nullptr;
        }
        if (_acquireImage()) {
            // Whatever is sent next waits for the image: the frame, or a read that waits for the GPU before the frame ends.
            _device.WaitForImage(_imageAvailable[_frameSlot].get());
            // What the image holds does not matter: the first thing done with it makes it what it needs.
            _device.GetCommands().Discard(_images[*_imageIndex]);
        }
    }
    return _imageIndex ? &_images[*_imageIndex] : nullptr;
}

void GpuSwapchain::Present() {
    if (!_imageIndex) {
        _device.EndFrame();
        return;
    }
    _device.GetCommands().PrepareToPresent(_images[*_imageIndex]);
    const VkSemaphore renderFinished{_renderFinished[*_imageIndex].get()};
    _device.EndFrame(renderFinished);

    const VkSwapchainKHR swapchain{_swapchain.get()};
    const VkPresentInfoKHR info{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &renderFinished,
        .swapchainCount = 1,
        .pSwapchains = &swapchain,
        .pImageIndices = &*_imageIndex,
    };
    const VkResult presented{vkQueuePresentKHR(_device.GetQueue(), &info)};
    if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
        _isStale = true;
    } else {
        Check(presented, "vkQueuePresentKHR");
    }
    _frameSlot = (_frameSlot + 1) % VE::Gpu::FramesInFlight;
    _imageIndex.reset();
}

void GpuSwapchain::SetVSync(const GpuVSync vsync) {
    _isStale = _isStale || vsync != _vsync;
    _vsync = vsync;
}

#pragma region Getters

GpuFormat GpuSwapchain::GetFormat() const {
    return _format;
}

uint32_t GpuSwapchain::GetWidth() const {
    return _images.empty() ? 0 : _images.front().GetWidth();
}

uint32_t GpuSwapchain::GetHeight() const {
    return _images.empty() ? 0 : _images.front().GetHeight();
}

#pragma endregion

bool GpuSwapchain::_create() {
    const VkPhysicalDevice physicalDevice{_device.GetPhysicalDevice()};
    VkSurfaceCapabilitiesKHR capabilities{};
    Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, _surface.get(), &capabilities), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    const std::optional<VkExtent2D> extent{ChooseExtent(_window, capabilities)};
    if (!extent) {
        return false;
    }
    if ((capabilities.supportedUsageFlags & ImageUsage) != ImageUsage) {
        throw std::runtime_error("The images of the window cannot be drawn on and copied to, as the engine does");
    }

    // The images that go are used by the frames in flight, and by the display, until the GPU is done with them.
    _images.clear();
    _device.WaitIdle();
    const VkSwapchainCreateInfoKHR info{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = _surface.get(),
        .minImageCount = ChooseImageCount(capabilities),
        .imageFormat = VE::Vulkan::ToVulkan(_format),
        .imageColorSpace = WindowColorSpace,
        .imageExtent = *extent,
        .imageArrayLayers = 1,
        .imageUsage = ImageUsage,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = capabilities.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = ChoosePresentMode(physicalDevice, _surface.get(), _vsync),
        .clipped = VK_TRUE,
        .oldSwapchain = _swapchain.get(),
    };
    _swapchain = VE::Vulkan::Create("vkCreateSwapchainKHR", vkCreateSwapchainKHR, _device.GetDevice(), info);
    _isStale = false;
    _wrapImages(extent->width, extent->height);
    Log::Info("Swapchain {}x{}, {} images, {}", extent->width, extent->height, _images.size(), _vsync == GpuVSync::On ? "with vsync" : "without vsync");
    return true;
}

void GpuSwapchain::_wrapImages(const uint32_t width, const uint32_t height) {
    for (const VkImage image : Enumerate<VkImage>("vkGetSwapchainImagesKHR", vkGetSwapchainImagesKHR, _device.GetDevice(), _swapchain.get())) {
        _images.push_back(GpuImage::Wrap(_device, image, {.Width = width, .Height = height, .Format = _format, .Usage = GpuImageUsage::ColorAttachment}));
    }
    // One for each image, kept when the swapchain is made again: showing an image may still be waiting for its own.
    while (_renderFinished.size() < _images.size()) {
        _renderFinished.push_back(MakeSemaphore(_device.GetDevice()));
    }
}

bool GpuSwapchain::_acquireImage() {
    uint32_t index{};
    const VkResult acquired{vkAcquireNextImageKHR(_device.GetDevice(), _swapchain.get(), NoTimeout, _imageAvailable[_frameSlot].get(), VK_NULL_HANDLE, &index)};
    // A suboptimal one is an image all the same: the next is of the new size.
    _isStale = acquired == VK_ERROR_OUT_OF_DATE_KHR || acquired == VK_SUBOPTIMAL_KHR;
    if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
        return false;
    }
    if (acquired != VK_SUBOPTIMAL_KHR) {
        Check(acquired, "vkAcquireNextImageKHR");
    }
    _imageIndex = index;
    return true;
}
