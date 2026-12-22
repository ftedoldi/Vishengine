#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace VE::Gpu {

/// @brief The staging memory is made in chunks of this size, or of the size of what is sent when that is larger.
constexpr std::size_t StagingChunkBytes{16u << 20};

/// @brief When the commands being recorded read more staging memory than this, they are sent and waited for before more is used.
constexpr std::size_t MaxPendingStagingBytes{64u << 20};

}

/// @brief Where bytes are in the staging memory.
struct GpuStagedBytes {
    VkBuffer Buffer{};
    std::size_t Offset{};
};

/// @brief Memory that the CPU writes, where what is sent to a buffer or an image waits for the commands that copy it.
/// @see "Review" in Docs/Vulkan.md.
class GpuStagingMemory {
public:
    explicit GpuStagingMemory(GpuDevice& device);

    /// @brief Keeps a copy of bytes for the commands that are recorded now, which can read them there until they are done.
    [[nodiscard]] GpuStagedBytes Write(std::span<const std::byte> bytes);

    /// @brief Frees what the GPU is done with and nothing used for a while.
    void Trim(uint64_t completedSerial);

#pragma region Getters

    /// @brief The bytes that the commands being recorded read.
    [[nodiscard]] std::size_t GetPendingBytes() const;

    /// @brief The bytes of all of it.
    [[nodiscard]] std::size_t GetBytes() const;

#pragma endregion

private:
    struct Chunk {
        VE::Vulkan::AllocatedBuffer Buffer{};
        std::size_t UsedBytes{0};
        // The submission whose commands read it: the one being recorded, or one that was sent.
        uint64_t Serial{0};
    };

    // A chunk with room for bytes, which are the last ones of what it uses.
    [[nodiscard]] Chunk& _allocate(std::size_t bytes);

    GpuDevice& _device;

    std::vector<Chunk> _chunks{};
};
