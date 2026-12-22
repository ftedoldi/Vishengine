#include "GpuBuffer.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <cassert>
#include <utility>

namespace {

using VE::Vulkan::Check;

VkBufferUsageFlags ToVulkan(const GpuBufferUsage usage) {
    VkBufferUsageFlags flags{VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    const auto has{[usage](const GpuBufferUsage wanted) { return (std::to_underlying(usage) & std::to_underlying(wanted)) != 0; }};
    flags |= has(GpuBufferUsage::Storage) ? VK_BUFFER_USAGE_STORAGE_BUFFER_BIT : 0;
    flags |= has(GpuBufferUsage::Uniform) ? VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT : 0;
    flags |= has(GpuBufferUsage::Vertex) ? VK_BUFFER_USAGE_VERTEX_BUFFER_BIT : 0;
    flags |= has(GpuBufferUsage::Index) ? VK_BUFFER_USAGE_INDEX_BUFFER_BIT : 0;
    flags |= has(GpuBufferUsage::Indirect) ? VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT : 0;
    return flags;
}

}

GpuBuffer::GpuBuffer(GpuDevice& device, const GpuBufferUsage usage) : _device{&device}, _id{device.MakeId()}, _usage{usage} {}

GpuBuffer::GpuBuffer(GpuDevice& device, const GpuBufferUsage usage, const std::size_t bytes) : GpuBuffer{device, usage} {
    Reallocate(bytes);
}

GpuBuffer::~GpuBuffer() {
    _free();
}

GpuBuffer::GpuBuffer(GpuBuffer&& other) noexcept
    : _device{std::exchange(other._device, nullptr)},
      _id{std::exchange(other._id, 0)},
      _usage{other._usage},
      _buffer{std::exchange(other._buffer, VK_NULL_HANDLE)},
      _allocation{std::exchange(other._allocation, nullptr)},
      _bytes{std::exchange(other._bytes, 0)} {}

GpuBuffer& GpuBuffer::operator=(GpuBuffer&& other) noexcept {
    if (this != &other) {
        _free();
        _device = std::exchange(other._device, nullptr);
        _id = std::exchange(other._id, 0);
        _usage = other._usage;
        _buffer = std::exchange(other._buffer, VK_NULL_HANDLE);
        _allocation = std::exchange(other._allocation, nullptr);
        _bytes = std::exchange(other._bytes, 0);
    }
    return *this;
}

#pragma region Storage

void GpuBuffer::Reallocate(const std::size_t bytes) {
    assert(_device != nullptr && bytes > 0);
    _retire();

    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = bytes,
        .usage = ToVulkan(_usage),
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    // In the memory of the GPU itself: the CPU reaches it through the commands.
    constexpr VmaAllocationCreateInfo allocationInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    VmaAllocation allocation{};
    Check(vmaCreateBuffer(_device->GetAllocator(), &bufferInfo, &allocationInfo, &_buffer, &allocation, nullptr), "vmaCreateBuffer");
    _allocation = allocation;
    _bytes = bytes;
    // What was bound to the old storage is bound to the new one, as it is for an OpenGL buffer that gets new storage.
    _device->GetCommands().Rebind(*this);
}

void GpuBuffer::SetData(const std::span<const std::byte> bytes) {
    if (bytes.empty()) {
        // A buffer of no bytes has no storage: what is bound to it reads zeros, until it has some again.
        if (HasStorage()) {
            _retire();
            _device->GetCommands().Rebind(*this);
        }
        return;
    }
    // An update is ordered with the other commands: only another size needs another storage.
    if (bytes.size() != _bytes) {
        Reallocate(bytes.size());
    }
    Update(0, bytes);
}

#pragma endregion

void GpuBuffer::Update(const std::size_t offset, const std::span<const std::byte> bytes) const {
    _device->GetCommands().Update(*this, offset, bytes);
}

#pragma region Getters

uint64_t GpuBuffer::GetId() const {
    return _id;
}

VkBuffer GpuBuffer::GetHandle() const {
    return _buffer;
}

std::size_t GpuBuffer::GetBytes() const {
    return _bytes;
}

bool GpuBuffer::HasStorage() const {
    return _buffer != VK_NULL_HANDLE;
}

#pragma endregion

void GpuBuffer::_free() {
    // One made by default, or moved from, has no device, and nothing is bound to it.
    if (_device != nullptr) {
        _device->GetCommands().Unbind(*this);
        _retire();
    }
}

void GpuBuffer::_retire() {
    if (_buffer == VK_NULL_HANDLE) {
        return;
    }
    // Commands that were recorded may still use it.
    _device->Retire([allocator = _device->GetAllocator(), buffer = _buffer, allocation = _allocation] {
        vmaDestroyBuffer(allocator, buffer, allocation);
    });
    _buffer = VK_NULL_HANDLE;
    _allocation = nullptr;
    _bytes = 0;
}
