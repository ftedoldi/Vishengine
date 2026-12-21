#pragma once

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <vector>

struct VmaAllocation_T;

class GpuDevice;

// A place in the staging memory: the CPU writes at Mapped, and the GPU copies from Buffer at Offset.
struct GpuStagingSpace {
    VkBuffer Buffer{};
    std::size_t Offset{};
    std::byte* Mapped{};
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

    // Space for bytes, which the commands that are recorded now read.
    [[nodiscard]] GpuStagingSpace Allocate(std::size_t bytes);

    // The commands that read what was allocated since the last time were sent, with this serial.
    void OnSubmitted(uint64_t serial);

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

    GpuDevice& _device;

    std::vector<Chunk> _chunks;
};
