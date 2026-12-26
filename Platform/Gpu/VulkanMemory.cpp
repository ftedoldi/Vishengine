#include "VulkanMemory.h"

#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/VulkanCalls.h"
#include "Platform/Gpu/VulkanCheck.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <utility>

namespace {

// Memory that the CPU writes in order is not cached, and memory that it reads is.
VmaAllocationCreateInfo AllocationInfoFor(const VE::Vulkan::MemoryAccess access) {
    using VE::Vulkan::MemoryAccess;
    switch (access) {
        case MemoryAccess::Gpu:
            return {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
        case MemoryAccess::CpuWrites:
            return {.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
        case MemoryAccess::CpuReads:
            return {.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
    }
    std::unreachable();
}

}

namespace VE::Vulkan {

void AllocatorDeleter::operator()(const VmaAllocator allocator) const {
    vmaDestroyAllocator(allocator);
}

void MemoryDeleter::operator()(const VkBuffer buffer) const {
    vmaDestroyBuffer(Allocator, buffer, Allocation);
}

void MemoryDeleter::operator()(const VkImage image) const {
    if (Allocator != nullptr) {
        vmaDestroyImage(Allocator, image, Allocation);
    }
}

UniqueAllocator MakeAllocator(const VkInstance instance, const VkPhysicalDevice physicalDevice, const VkDevice device) {
    const VmaAllocatorCreateInfo info{
        .physicalDevice = physicalDevice,
        .device = device,
        .instance = instance,
        .vulkanApiVersion = VK_API_VERSION_1_3,
    };
    VmaAllocator allocator{};
    Check(vmaCreateAllocator(&info, &allocator), "vmaCreateAllocator");
    return UniqueAllocator{allocator};
}

AllocatedBuffer MakeBuffer(const VmaAllocator allocator, const std::size_t bytes, const uint32_t usage, const MemoryAccess access) {
    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = bytes,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    const VmaAllocationCreateInfo allocationInfo{AllocationInfoFor(access)};
    VkBuffer buffer{};
    VmaAllocation allocation{};
    VmaAllocationInfo allocated{};
    Check(vmaCreateBuffer(allocator, &bufferInfo, &allocationInfo, &buffer, &allocation, &allocated), "vmaCreateBuffer");
    return {.Handle = Unique<VkBuffer, MemoryDeleter>{buffer, {.Allocator = allocator, .Allocation = allocation}},
            .Bytes = bytes,
            .Mapped = static_cast<std::byte*>(allocated.pMappedData)};
}

void Flush(const AllocatedBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    const MemoryDeleter& memory{buffer.Handle.get_deleter()};
    Check(vmaFlushAllocation(memory.Allocator, memory.Allocation, offset, bytes), "vmaFlushAllocation");
}

void Invalidate(const AllocatedBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    const MemoryDeleter& memory{buffer.Handle.get_deleter()};
    Check(vmaInvalidateAllocation(memory.Allocator, memory.Allocation, offset, bytes), "vmaInvalidateAllocation");
}

uint32_t LayersOf(const GpuImageSpec& spec) {
    return spec.IsCube ? 6 : 1;
}

UniqueImage MakeImage(const VmaAllocator allocator, const GpuImageSpec& spec) {
    const VkImageCreateInfo imageInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .flags = spec.IsCube ? static_cast<VkImageCreateFlags>(VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT) : 0u,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = ToVulkan(spec.Format),
        .extent = {spec.Width, spec.Height, 1},
        .mipLevels = spec.MipLevels,
        .arrayLayers = LayersOf(spec),
        .samples = static_cast<VkSampleCountFlagBits>(spec.Samples),
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = ToVulkan(spec.Usage),
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    // An image that is drawn on has memory of its own, as the allocator advises.
    const bool isAttachment{HasAny(spec.Usage, GpuImageUsage::ColorAttachment | GpuImageUsage::DepthAttachment)};
    const VmaAllocationCreateInfo allocationInfo{
        .flags = isAttachment ? static_cast<VmaAllocationCreateFlags>(VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT) : 0u,
        .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
    };
    VkImage image{};
    VmaAllocation allocation{};
    Check(vmaCreateImage(allocator, &imageInfo, &allocationInfo, &image, &allocation, nullptr), "vmaCreateImage");
    return UniqueImage{image, {.Allocator = allocator, .Allocation = allocation}};
}

Unique<VkImageView> MakeImageView(const VkDevice device, const VkImage image, const GpuImageSpec& spec, const uint32_t levels, const uint32_t firstLevel) {
    const VkImageViewCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image,
        .viewType = spec.IsCube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D,
        .format = ToVulkan(spec.Format),
        .subresourceRange = {.aspectMask = AspectOf(spec.Format), .baseMipLevel = firstLevel, .levelCount = levels, .layerCount = LayersOf(spec)},
    };
    return Create("vkCreateImageView", vkCreateImageView, device, info);
}

}
