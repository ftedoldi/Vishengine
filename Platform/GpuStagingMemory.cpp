#include "GpuStagingMemory.h"

#include "Platform/GpuConstants.h"
#include "Platform/GpuDevice.h"
#include "Platform/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <algorithm>
#include <iterator>

namespace {

using VE::Vulkan::Check;

// What the offsets in a chunk are multiples of: more than any copy asks for.
constexpr std::size_t Alignment{256};

// A chunk is freed when this many submissions passed since the one that read it: about two seconds of frames.
constexpr uint64_t IdleSubmissions{120};

// The serial of a chunk that the commands being recorded read: they are not sent yet.
constexpr uint64_t Recording{0};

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
    // The submission whose commands read it.
    uint64_t Serial{Recording};
};

GpuStagingMemory::GpuStagingMemory(GpuDevice& device) : _device{device} {}

GpuStagingMemory::~GpuStagingMemory() {
    // The device waited for the GPU.
    for (const Chunk& chunk : _chunks) {
        vmaDestroyBuffer(_device.GetAllocator(), chunk.Buffer, chunk.Allocation);
    }
}

GpuStagingSpace GpuStagingMemory::Allocate(const std::size_t bytes) {
    // A chunk that the commands being recorded already read, with room.
    for (Chunk& chunk : _chunks) {
        const std::size_t offset{AlignUp(chunk.Used, Alignment)};
        if (chunk.Serial == Recording && offset + bytes <= chunk.Size) {
            chunk.Used = offset + bytes;
            return {.Buffer = chunk.Buffer, .Offset = offset, .Mapped = chunk.Mapped + offset};
        }
    }

    // Else the first that the GPU is done with, large enough: the ones after it stay unused, and are freed.
    const uint64_t completed{_device.GetCompletedSerial()};
    auto found{std::ranges::find_if(_chunks, [completed, bytes](const Chunk& chunk) {
        return chunk.Serial != Recording && chunk.Serial <= completed && chunk.Size >= bytes;
    })};
    if (found == _chunks.end()) {
        _chunks.push_back(_makeChunk(std::max(VE::Gpu::StagingChunkBytes, AlignUp(bytes, Alignment))));
        found = std::prev(_chunks.end());
    }
    found->Used = bytes;
    found->Serial = Recording;
    return {.Buffer = found->Buffer, .Offset = 0, .Mapped = found->Mapped};
}

void GpuStagingMemory::OnSubmitted(const uint64_t serial) {
    for (Chunk& chunk : _chunks) {
        if (chunk.Serial == Recording) {
            chunk.Serial = serial;
        }
    }
}

void GpuStagingMemory::Trim(const uint64_t completedSerial) {
    std::erase_if(_chunks, [this, completedSerial](const Chunk& chunk) {
        if (chunk.Serial == Recording || chunk.Serial + IdleSubmissions > completedSerial) {
            return false;
        }
        vmaDestroyBuffer(_device.GetAllocator(), chunk.Buffer, chunk.Allocation);
        return true;
    });
}

#pragma region Getters

std::size_t GpuStagingMemory::GetPendingBytes() const {
    std::size_t bytes{0};
    for (const Chunk& chunk : _chunks) {
        bytes += chunk.Serial == Recording ? chunk.Used : 0;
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
