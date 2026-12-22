#include "GpuPlaceholders.h"

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <cstddef>

namespace {

using VE::Vulkan::Check;

// As large as any block of a shader: a shader that finds the placeholder reads zeros, not what is beyond it.
constexpr std::size_t BufferBytes{4096};

struct MadeImage {
    VkImage Image{};
    VkImageView View{};
    VmaAllocation_T* Allocation{};
};

// An image of one texel that the shaders sample, to be cleared with a copy command.
MadeImage MakeTexel(const GpuDevice& device, const VkFormat format, const VkImageUsageFlags usage, const VkImageAspectFlags aspect) {
    const VkImageCreateInfo imageInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = {1, 1, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    constexpr VmaAllocationCreateInfo allocationInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    MadeImage made{};
    VmaAllocation allocation{};
    Check(vmaCreateImage(device.GetAllocator(), &imageInfo, &allocationInfo, &made.Image, &allocation, nullptr), "vmaCreateImage");
    made.Allocation = allocation;
    const VkImageViewCreateInfo viewInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = made.Image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {.aspectMask = aspect, .levelCount = 1, .layerCount = 1},
    };
    Check(vkCreateImageView(device.GetDevice(), &viewInfo, nullptr, &made.View), "vkCreateImageView");
    return made;
}

}

GpuPlaceholders::GpuPlaceholders(GpuDevice& device) : _device{device} {
    constexpr VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = BufferBytes,
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                 VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    constexpr VmaAllocationCreateInfo allocationInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    VmaAllocation allocation{};
    Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &_buffer, &allocation, nullptr), "vmaCreateBuffer");
    _bufferAllocation = allocation;

    const MadeImage color{MakeTexel(_device, VK_FORMAT_R8G8B8A8_UNORM, 0, VK_IMAGE_ASPECT_COLOR_BIT)};
    _color = {.Image = color.Image, .View = color.View, .Sampler = _device.GetSampler({}).GetHandle(), .Aspect = VK_IMAGE_ASPECT_COLOR_BIT};
    _colorAllocation = color.Allocation;

    const MadeImage depth{MakeTexel(_device, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT)};
    _depth = {.Image = depth.Image, .View = depth.View, .Sampler = _device.GetSampler({.Compare = true}).GetHandle(), .Aspect = VK_IMAGE_ASPECT_DEPTH_BIT};
    _depthAllocation = depth.Allocation;
}

GpuPlaceholders::~GpuPlaceholders() {
    // The device waited for the GPU.
    vkDestroyImageView(_device.GetDevice(), _color.View, nullptr);
    vmaDestroyImage(_device.GetAllocator(), _color.Image, _colorAllocation);
    vkDestroyImageView(_device.GetDevice(), _depth.View, nullptr);
    vmaDestroyImage(_device.GetAllocator(), _depth.Image, _depthAllocation);
    vmaDestroyBuffer(_device.GetAllocator(), _buffer, _bufferAllocation);
}

void GpuPlaceholders::Fill(const VkCommandBuffer commandBuffer, GpuImageLayouts& layouts) {
    _isFilled = true;
    vkCmdFillBuffer(commandBuffer, _buffer, 0, VK_WHOLE_SIZE, 0);

    layouts.Transition(commandBuffer, _color.Image, _color.Aspect, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    constexpr VkClearColorValue white{.float32 = {1.f, 1.f, 1.f, 1.f}};
    const VkImageSubresourceRange colorRange{.aspectMask = _color.Aspect, .levelCount = 1, .layerCount = 1};
    vkCmdClearColorImage(commandBuffer, _color.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &white, 1, &colorRange);
    layouts.Transition(commandBuffer, _color.Image, _color.Aspect, 1, VE::Gpu::ReadLayoutOf(false));

    layouts.Transition(commandBuffer, _depth.Image, _depth.Aspect, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    constexpr VkClearDepthStencilValue farDepth{.depth = 1.f, .stencil = 0};
    const VkImageSubresourceRange depthRange{.aspectMask = _depth.Aspect, .levelCount = 1, .layerCount = 1};
    vkCmdClearDepthStencilImage(commandBuffer, _depth.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &farDepth, 1, &depthRange);
    layouts.Transition(commandBuffer, _depth.Image, _depth.Aspect, 1, VE::Gpu::ReadLayoutOf(true));
}

#pragma region Getters

bool GpuPlaceholders::IsFilled() const {
    return _isFilled;
}

VkBuffer GpuPlaceholders::GetBuffer() const {
    return _buffer;
}

const GpuPlaceholderImage& GpuPlaceholders::GetImage(const bool isDepth) const {
    return isDepth ? _depth : _color;
}

#pragma endregion
