#include "GpuHostBuffer.h"

#include "Platform/Gpu/GpuDevice.h"

#include <cassert>
#include <cstring>
#include <utility>

GpuHostBuffer::GpuHostBuffer(GpuDevice& device) : _device{device} {}

GpuHostBuffer::~GpuHostBuffer() {
    // A copy that was recorded may still write it.
    _device.KeepUntilDone(std::move(_storage));
}

void GpuHostBuffer::Reserve(const std::size_t bytes) {
    if (_storage.Bytes < bytes) {
        _device.KeepUntilDone(std::exchange(
            _storage, VE::Vulkan::MakeBuffer(_device.GetAllocator(), bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VE::Vulkan::MemoryAccess::CpuReads)));
    }
}

void GpuHostBuffer::Read(const std::span<std::byte> bytes) const {
    assert(bytes.size() <= _storage.Bytes);
    if (!bytes.empty()) {
        VE::Vulkan::Invalidate(_storage, 0, bytes.size());
        std::memcpy(bytes.data(), _storage.Mapped, bytes.size());
    }
}

#pragma region Getters

VkBuffer GpuHostBuffer::GetHandle() const {
    return _storage.Handle.get();
}

std::size_t GpuHostBuffer::GetBytes() const {
    return _storage.Bytes;
}

#pragma endregion
