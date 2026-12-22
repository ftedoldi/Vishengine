#include "GpuHostBuffer.h"

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <cassert>
#include <cstring>

namespace {

using VE::Vulkan::Check;

}

GpuHostBuffer::GpuHostBuffer(GpuDevice& device) : _device{device} {}

GpuHostBuffer::~GpuHostBuffer() {
    _retire();
}

void GpuHostBuffer::Reserve(const std::size_t bytes) {
    if (_bytes >= bytes) {
        return;
    }
    _retire();
    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = bytes,
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    // Memory that the CPU reads with no order: it is read back, so it is the kind that is cached.
    constexpr VmaAllocationCreateInfo allocationInfo{
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO,
    };
    VmaAllocation allocation{};
    VmaAllocationInfo allocationResult{};
    Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &_buffer, &allocation, &allocationResult), "vmaCreateBuffer");
    _allocation = allocation;
    _mapped = static_cast<std::byte*>(allocationResult.pMappedData);
    _bytes = bytes;
}

void GpuHostBuffer::Read(const std::span<std::byte> bytes) const {
    assert(bytes.size() <= _bytes);
    // The memory may be of a kind that the CPU caches: it is told that the GPU wrote it.
    Check(vmaInvalidateAllocation(_device.GetAllocator(), _allocation, 0, bytes.size()), "vmaInvalidateAllocation");
    std::memcpy(bytes.data(), _mapped, bytes.size());
}

#pragma region Getters

VkBuffer GpuHostBuffer::GetHandle() const {
    return _buffer;
}

std::size_t GpuHostBuffer::GetBytes() const {
    return _bytes;
}

#pragma endregion

void GpuHostBuffer::_retire() {
    if (_buffer == VK_NULL_HANDLE) {
        return;
    }
    // A copy that was recorded may still write it.
    _device.Retire([allocator = _device.GetAllocator(), buffer = _buffer, allocation = _allocation] { vmaDestroyBuffer(allocator, buffer, allocation); });
    _buffer = VK_NULL_HANDLE;
    _allocation = nullptr;
    _mapped = nullptr;
    _bytes = 0;
}
