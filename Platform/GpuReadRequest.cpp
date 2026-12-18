#include "GpuReadRequest.h"

#include "Platform/GpuBuffer.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Platform/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <cassert>
#include <cstring>

namespace {

using VE::Vulkan::Check;

}

GpuReadRequest::GpuReadRequest(GpuDevice& device) : _device{device} {}

GpuReadRequest::~GpuReadRequest() {
    if (_buffer != VK_NULL_HANDLE) {
        // The copy may not be done.
        _device.Retire([allocator = _device.GetAllocator(), buffer = _buffer, allocation = _allocation] { vmaDestroyBuffer(allocator, buffer, allocation); });
    }
}

void GpuReadRequest::Request(const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(!_serial && bytes > 0);
    if (_capacity < bytes) {
        if (_buffer != VK_NULL_HANDLE) {
            _device.Retire([allocator = _device.GetAllocator(), old = _buffer, allocation = _allocation] { vmaDestroyBuffer(allocator, old, allocation); });
        }
        const VkBufferCreateInfo bufferInfo{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = bytes,
            .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };
        // Memory that the CPU reads with no order: it is read back, so it is the kind that is cached.
        const VmaAllocationCreateInfo allocationInfo{
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO,
        };
        VmaAllocation allocation{};
        VmaAllocationInfo allocationResult{};
        Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &_buffer, &allocation, &allocationResult), "vmaCreateBuffer");
        _allocation = allocation;
        _mapped = static_cast<std::byte*>(allocationResult.pMappedData);
        _capacity = bytes;
    }
    _device.GetCommands().CopyToHost(buffer, offset, _buffer, bytes);
    _serial = _device.GetCurrentSerial();
    _requestedBytes = bytes;
}

bool GpuReadRequest::IsPending() const {
    return _serial.has_value();
}

bool GpuReadRequest::IsReady() const {
    return _serial && _device.IsComplete(*_serial);
}

void GpuReadRequest::_takeBytes(const std::span<std::byte> bytes) {
    assert(_serial && bytes.size() <= _requestedBytes);
    // Waits for the copy, if the GPU has not made it, and sends it first if it is still to be sent.
    _device.WaitFor(*_serial);
    Check(vmaInvalidateAllocation(_device.GetAllocator(), _allocation, 0, bytes.size()), "vmaInvalidateAllocation");
    std::memcpy(bytes.data(), _mapped, bytes.size());
    _serial.reset();
}
