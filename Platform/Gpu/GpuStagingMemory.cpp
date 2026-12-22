#include "GpuStagingMemory.h"

#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <algorithm>
#include <cstring>

namespace {

using VE::Vulkan::Check;

// What the offsets in a chunk are multiples of: more than any copy asks for.
constexpr std::size_t Alignment{256};

// A chunk is freed when this many submissions passed since the one that read it: about two seconds of frames.
constexpr uint64_t IdleSubmissions{120};

std::size_t AlignUp(const std::size_t value, const std::size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

}

struct GpuStagingMemory::Chunk {
    VkBuffer Buffer{};
    VmaAllocation_T* Allocation{};
    std::byte* Mapped{};
    std::size_t Size{};
    std::size_t Used{};
    // The submission whose commands read it: the one being recorded, or one that was sent.
    uint64_t Serial{};
};

GpuStagingMemory::GpuStagingMemory(GpuDevice& device) : _device{device} {}

GpuStagingMemory::~GpuStagingMemory() {
    // The device waited for the GPU.
    for (const Chunk& chunk : _chunks) {
        vmaDestroyBuffer(_device.GetAllocator(), chunk.Buffer, chunk.Allocation);
    }
}

GpuStagedBytes GpuStagingMemory::Write(const std::span<const std::byte> bytes) {
    const Chunk& chunk{_allocate(bytes.size())};
    const std::size_t offset{chunk.Used - bytes.size()};
    std::memcpy(chunk.Mapped + offset, bytes.data(), bytes.size());
    // The memory may be of a kind whose writes the GPU does not see by itself.
    Check(vmaFlushAllocation(_device.GetAllocator(), chunk.Allocation, offset, bytes.size()), "vmaFlushAllocation");
    return {.Buffer = chunk.Buffer, .Offset = offset};
}

void GpuStagingMemory::Trim(const uint64_t completedSerial) {
    const auto idle{std::ranges::partition(_chunks, [completedSerial](const Chunk& chunk) { return chunk.Serial + IdleSubmissions > completedSerial; })};
    for (const Chunk& chunk : idle) {
        vmaDestroyBuffer(_device.GetAllocator(), chunk.Buffer, chunk.Allocation);
    }
    _chunks.erase(idle.begin(), idle.end());
}

#pragma region Getters

std::size_t GpuStagingMemory::GetPendingBytes() const {
    const uint64_t recording{_device.GetCurrentSerial()};
    std::size_t bytes{0};
    for (const Chunk& chunk : _chunks) {
        bytes += chunk.Serial == recording ? chunk.Used : 0;
    }
    return bytes;
}

std::size_t GpuStagingMemory::GetBytes() const {
    std::size_t bytes{0};
    for (const Chunk& chunk : _chunks) {
        bytes += chunk.Size;
    }
    return bytes;
}

#pragma endregion

GpuStagingMemory::Chunk GpuStagingMemory::_makeChunk(const std::size_t bytes) const {
    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = bytes,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    // Memory that the CPU writes from its start to its end and never reads: the kind that is not cached.
    constexpr VmaAllocationCreateInfo allocationInfo{
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO,
    };
    Chunk chunk{.Size = bytes};
    VmaAllocationInfo allocation{};
    Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &chunk.Buffer, &chunk.Allocation, &allocation), "vmaCreateBuffer");
    chunk.Mapped = static_cast<std::byte*>(allocation.pMappedData);
    return chunk;
}

GpuStagingMemory::Chunk& GpuStagingMemory::_allocate(const std::size_t bytes) {
    // A chunk that the commands being recorded already read, with room.
    const uint64_t recording{_device.GetCurrentSerial()};
    for (Chunk& chunk : _chunks) {
        const std::size_t offset{AlignUp(chunk.Used, Alignment)};
        if (chunk.Serial == recording && offset + bytes <= chunk.Size) {
            chunk.Used = offset + bytes;
            return chunk;
        }
    }

    // Else the first that the GPU is done with, large enough: the ones after it stay unused, and are freed.
    const uint64_t completed{_device.GetCompletedSerial()};
    const auto found{std::ranges::find_if(_chunks, [completed, bytes](const Chunk& chunk) {
        return chunk.Serial <= completed && chunk.Size >= bytes;
    })};
    Chunk& chunk{found != _chunks.end() ? *found : _chunks.emplace_back(_makeChunk(std::max(VE::Gpu::StagingChunkBytes, AlignUp(bytes, Alignment))))};
    chunk.Used = bytes;
    chunk.Serial = recording;
    return chunk;
}
