#include "GpuBuffer.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <algorithm>
#include <cassert>
#include <utility>

GpuBuffer::GpuBuffer(GpuDevice& device, const GpuBufferUsage usage) : _device{&device}, _id{device.MakeId()}, _usage{usage} {}

GpuBuffer::GpuBuffer(GpuDevice& device, const GpuBufferUsage usage, const std::size_t bytes) : GpuBuffer{device, usage} {
    Reallocate(bytes);
}

GpuBuffer::~GpuBuffer() {
    _release();
}

GpuBuffer::GpuBuffer(GpuBuffer&& other) noexcept
    : _device{std::exchange(other._device, nullptr)}, _id{std::exchange(other._id, 0)}, _usage{other._usage}, _storage{std::exchange(other._storage, {})} {}

GpuBuffer& GpuBuffer::operator=(GpuBuffer&& other) noexcept {
    if (this != &other) {
        _release();
        _device = std::exchange(other._device, nullptr);
        _id = std::exchange(other._id, 0);
        _usage = other._usage;
        _storage = std::exchange(other._storage, {});
    }
    return *this;
}

#pragma region Storage

void GpuBuffer::Reallocate(const std::size_t bytes) {
    assert(_device != nullptr && bytes > 0);
    _replaceStorage(VE::Vulkan::MakeBuffer(_device->GetAllocator(), bytes, VE::Vulkan::ToVulkan(_usage), VE::Vulkan::MemoryAccess::Gpu));
}

void GpuBuffer::Reserve(const std::size_t bytes) {
    if (bytes > GetBytes()) {
        Reallocate(std::max(bytes, GetBytes() * 2));
    }
}

void GpuBuffer::Grow(const std::size_t bytes) {
    assert(bytes >= GetBytes());
    if (!HasStorage()) {
        Reallocate(bytes);
        return;
    }
    GpuBuffer grown{*_device, _usage, bytes};
    _device->GetCommands().Copy(*this, 0, grown, 0, GetBytes());
    _replaceStorage(std::exchange(grown._storage, {}));
}

void GpuBuffer::SetData(const std::span<const std::byte> bytes) {
    if (bytes.empty()) {
        // What is bound to it reads zeros, until it has storage again.
        if (HasStorage()) {
            _replaceStorage({});
        }
        return;
    }
    // An update is ordered with the other commands: only another size needs another storage.
    if (bytes.size() != GetBytes()) {
        Reallocate(bytes.size());
    }
    Update(0, bytes);
}

#pragma endregion

#pragma region Contents

void GpuBuffer::Update(const std::size_t offset, const std::span<const std::byte> bytes) const {
    _device->GetCommands().Update(*this, offset, bytes);
}

#pragma endregion

#pragma region Getters

uint64_t GpuBuffer::GetId() const {
    return _id;
}

VkBuffer GpuBuffer::GetHandle() const {
    return _storage.Handle.get();
}

std::size_t GpuBuffer::GetBytes() const {
    return _storage.Bytes;
}

bool GpuBuffer::HasStorage() const {
    return _storage.Handle != nullptr;
}

#pragma endregion

void GpuBuffer::_replaceStorage(VE::Vulkan::AllocatedBuffer storage) {
    _device->KeepUntilDone(std::exchange(_storage, std::move(storage)));
    _device->GetCommands().Rebind(*this);
}

void GpuBuffer::_release() {
    // One made by default, or moved from, has no device, and nothing is bound to it.
    if (_device != nullptr) {
        _device->GetCommands().Unbind(*this);
        _device->KeepUntilDone(std::exchange(_storage, {}));
        _device = nullptr;
    }
}

void GpuBuffer::_readBytes(const std::size_t offset, const std::span<std::byte> bytes) const {
    _device->GetCommands().Read(*this, offset, bytes);
}
