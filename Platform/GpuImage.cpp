#include "GpuImage.h"

#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Platform/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <utility>

namespace {

using VE::Vulkan::Check;

bool IsDepthFormat(const VkFormat format) {
    return format == VK_FORMAT_D32_SFLOAT || format == VK_FORMAT_D24_UNORM_S8_UINT || format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D16_UNORM;
}

VkImageUsageFlags ToVulkan(const GpuImageUsage usage) {
    VkImageUsageFlags flags{VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    const auto has{[usage](const GpuImageUsage wanted) { return (static_cast<uint32_t>(usage) & static_cast<uint32_t>(wanted)) != 0; }};
    flags |= has(GpuImageUsage::Sampled) ? VK_IMAGE_USAGE_SAMPLED_BIT : 0;
    flags |= has(GpuImageUsage::ColorAttachment) ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0;
    flags |= has(GpuImageUsage::DepthAttachment) ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : 0;
    return flags;
}

}

GpuImage::GpuImage(GpuDevice& device, const GpuImageSpec& spec)
    : _device{&device},
      _id{device.MakeId()},
      _format{spec.Format},
      _width{spec.Width},
      _height{spec.Height},
      _mipLevels{spec.MipLevels},
      _isSampled{(static_cast<uint32_t>(spec.Usage) & static_cast<uint32_t>(GpuImageUsage::Sampled)) != 0} {
    const VkImageCreateInfo imageInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = spec.Format,
        .extent = {spec.Width, spec.Height, 1},
        .mipLevels = spec.MipLevels,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = ToVulkan(spec.Usage),
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    // An image that is drawn on has memory of its own, as the allocator advises.
    const bool isAttachment{(static_cast<uint32_t>(spec.Usage) & (static_cast<uint32_t>(GpuImageUsage::ColorAttachment) |
                                                                    static_cast<uint32_t>(GpuImageUsage::DepthAttachment))) != 0};
    const VmaAllocationCreateInfo allocationInfo{
        .flags = isAttachment ? static_cast<VmaAllocationCreateFlags>(VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT) : 0u,
        .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
    };
    VmaAllocation allocation{};
    Check(vmaCreateImage(_device->GetAllocator(), &imageInfo, &allocationInfo, &_image, &allocation, nullptr), "vmaCreateImage");
    _allocation = allocation;

    const VkImageViewCreateInfo viewInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = _image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = spec.Format,
        .subresourceRange = {.aspectMask = GetAspect(), .levelCount = spec.MipLevels, .layerCount = 1},
    };
    Check(vkCreateImageView(_device->GetDevice(), &viewInfo, nullptr, &_view), "vkCreateImageView");
}

GpuImage GpuImage::Wrap(GpuDevice& device, const VkImage image, const VkImageView view, const VkFormat format, const uint32_t width,
                        const uint32_t height) {
    // Without the device: the owner of the image destroys it.
    GpuImage wrapped{};
    wrapped._id = device.MakeId();
    wrapped._image = image;
    wrapped._view = view;
    wrapped._format = format;
    wrapped._width = width;
    wrapped._height = height;
    return wrapped;
}

GpuImage::~GpuImage() {
    _retire();
}

GpuImage::GpuImage(GpuImage&& other) noexcept
    : _device{std::exchange(other._device, nullptr)},
      _id{std::exchange(other._id, 0)},
      _image{std::exchange(other._image, VK_NULL_HANDLE)},
      _view{std::exchange(other._view, VK_NULL_HANDLE)},
      _allocation{std::exchange(other._allocation, nullptr)},
      _format{other._format},
      _width{other._width},
      _height{other._height},
      _mipLevels{other._mipLevels},
      _isSampled{other._isSampled} {}

GpuImage& GpuImage::operator=(GpuImage&& other) noexcept {
    if (this != &other) {
        _retire();
        _device = std::exchange(other._device, nullptr);
        _id = std::exchange(other._id, 0);
        _image = std::exchange(other._image, VK_NULL_HANDLE);
        _view = std::exchange(other._view, VK_NULL_HANDLE);
        _allocation = std::exchange(other._allocation, nullptr);
        _format = other._format;
        _width = other._width;
        _height = other._height;
        _mipLevels = other._mipLevels;
        _isSampled = other._isSampled;
    }
    return *this;
}

#pragma region Getters

uint64_t GpuImage::GetId() const {
    return _id;
}

VkImage GpuImage::GetHandle() const {
    return _image;
}

VkImageView GpuImage::GetView() const {
    return _view;
}

VkFormat GpuImage::GetFormat() const {
    return _format;
}

uint32_t GpuImage::GetWidth() const {
    return _width;
}

uint32_t GpuImage::GetHeight() const {
    return _height;
}

uint32_t GpuImage::GetMipLevels() const {
    return _mipLevels;
}

bool GpuImage::IsDepth() const {
    return IsDepthFormat(_format);
}

VkImageAspectFlags GpuImage::GetAspect() const {
    return IsDepth() ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
}

bool GpuImage::IsSampled() const {
    return _isSampled;
}

bool GpuImage::IsEmpty() const {
    return _image == VK_NULL_HANDLE;
}

#pragma endregion

void GpuImage::_retire() {
    // The image of someone else has no device here, and the owner destroys it.
    if (_device != nullptr && _image != VK_NULL_HANDLE) {
        // Nothing is bound to it any more, and its layout is not known any more.
        _device->GetCommands()._forgetImage(_image, _view);
        // Commands that were recorded may still use it.
        _device->Retire([allocator = _device->GetAllocator(), device = _device->GetDevice(), image = _image, view = _view, allocation = _allocation] {
            vkDestroyImageView(device, view, nullptr);
            vmaDestroyImage(allocator, image, allocation);
        });
    }
    _id = 0;
    _image = VK_NULL_HANDLE;
    _view = VK_NULL_HANDLE;
    _allocation = nullptr;
    _device = nullptr;
}
