#include "GpuStagingMemory.h"

#include "Platform/Gpu/GpuDevice.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <iterator>
#include <numeric>

namespace {

// What the offsets in a chunk are multiples of: more than any copy asks for.
constexpr std::size_t Alignment{256};

// A chunk is freed when this many submissions passed since the one that read it: about two seconds of frames.
constexpr uint64_t IdleSubmissions{120};

std::size_t AlignUp(const std::size_t value, const std::size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

}

GpuStagingMemory::GpuStagingMemory(GpuDevice& device) : _device{device} {}

GpuStagedBytes GpuStagingMemory::Write(const std::span<const std::byte> bytes) {
    const Chunk& chunk{_allocate(bytes.size())};
    const std::size_t offset{chunk.UsedBytes - bytes.size()};
    std::memcpy(chunk.Buffer.Mapped + offset, bytes.data(), bytes.size());
    VE::Vulkan::Flush(chunk.Buffer, offset, bytes.size());
    return {.Buffer = chunk.Buffer.Handle.get(), .Offset = offset};
}

void GpuStagingMemory::Trim(const uint64_t completedSerial) {
    std::erase_if(_chunks, [completedSerial](const Chunk& chunk) { return chunk.Serial + IdleSubmissions <= completedSerial; });
}

#pragma region Getters

std::size_t GpuStagingMemory::GetPendingBytes() const {
    const uint64_t recording{_device.GetCurrentSerial()};
    return std::transform_reduce(_chunks.begin(), _chunks.end(), 0uz, std::plus{},
                                 [recording](const Chunk& chunk) { return chunk.Serial == recording ? chunk.UsedBytes : 0; });
}

std::size_t GpuStagingMemory::GetBytes() const {
    return std::transform_reduce(_chunks.begin(), _chunks.end(), 0uz, std::plus{}, [](const Chunk& chunk) { return chunk.Buffer.Bytes; });
}

#pragma endregion

GpuStagingMemory::Chunk& GpuStagingMemory::_allocate(const std::size_t bytes) {
    // A chunk that the commands being recorded already read, with room.
    const uint64_t recording{_device.GetCurrentSerial()};
    for (Chunk& chunk : _chunks) {
        const std::size_t offset{AlignUp(chunk.UsedBytes, Alignment)};
        if (chunk.Serial == recording && offset + bytes <= chunk.Buffer.Bytes) {
            chunk.UsedBytes = offset + bytes;
            return chunk;
        }
    }

    // Else the first that the GPU is done with, large enough: the ones after it stay unused, and are freed.
    const uint64_t completed{_device.GetCompletedSerial()};
    auto found{std::ranges::find_if(_chunks, [completed, bytes](const Chunk& chunk) { return chunk.Serial <= completed && chunk.Buffer.Bytes >= bytes; })};
    if (found == _chunks.end()) {
        const std::size_t chunkBytes{std::max(VE::Gpu::StagingChunkBytes, AlignUp(bytes, Alignment))};
        _chunks.push_back({.Buffer = VE::Vulkan::MakeBuffer(_device.GetAllocator(), chunkBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VE::Vulkan::MemoryAccess::CpuWrites)});
        found = std::prev(_chunks.end());
    }
    found->UsedBytes = bytes;
    found->Serial = recording;
    return *found;
}
