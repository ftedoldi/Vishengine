#pragma once

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

struct VmaAllocation_T;

class GpuDevice;

// Where bytes are in the staging memory: the GPU copies them from Buffer at Offset.
struct GpuStagedBytes {
    VkBuffer Buffer{};
    std::size_t Offset{};
};

// Memory that the CPU writes and the GPU reads, where what is sent to a buffer or an image waits for the commands that copy it. It is made
// in chunks, used again when the GPU is done with them, and freed when nothing used them for a while. See "Review" in Docs/Vulkan.md.
class GpuStagingMemory {
public:
    explicit GpuStagingMemory(GpuDevice& device);

    ~GpuStagingMemory();

    GpuStagingMemory(const GpuStagingMemory&) = delete("owns memory of the GPU");

    GpuStagingMemory& operator=(const GpuStagingMemory&) = delete("owns memory of the GPU");

    GpuStagingMemory(GpuStagingMemory&&) = delete("owns memory of the GPU");

    GpuStagingMemory& operator=(GpuStagingMemory&&) = delete("owns memory of the GPU");

    // Keeps a copy of bytes for the commands that are recorded now, which read them from where it says. A chunk remembers the serial of
    // those commands, which the device gives: nobody has to say when they are sent.
    [[nodiscard]] GpuStagedBytes Write(std::span<const std::byte> bytes);

    // Frees the chunks that the GPU is done with and that nothing used for a while.
    void Trim(uint64_t completedSerial);

#pragma region Getters

    // The bytes that the commands being recorded read.
    [[nodiscard]] std::size_t GetPendingBytes() const;

    // The bytes of all the chunks.
    [[nodiscard]] std::size_t GetBytes() const;

#pragma endregion

private:
    struct Chunk;

    [[nodiscard]] Chunk _makeChunk(std::size_t bytes) const;

    // A chunk with room for bytes, which are the last ones of what it uses.
    [[nodiscard]] Chunk& _allocate(std::size_t bytes);

    GpuDevice& _device;

    std::vector<Chunk> _chunks;
};
