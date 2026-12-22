#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace VE::Gpu {

/**
 * \brief The least that the staging memory grows by, in bytes.
 */
constexpr std::size_t StagingChunkBytes{16u << 20};

/**
 * \brief How much staging memory the commands being recorded may read, in bytes. Before they read more, they are sent
 *  and waited for.
 */
constexpr std::size_t MaxPendingStagingBytes{64u << 20};

}

/**
 * \brief Where some bytes are in the staging memory.
 */
struct GpuStagedBytes {
    VkBuffer Buffer{};

    /**
     * \brief Where they begin, in bytes from the beginning of the buffer.
     */
    std::size_t Offset{};
};

/**
 * \brief Memory that the CPU writes, where what is sent to a buffer or an image waits for the commands that copy it.
 *  See "Review" in Docs/Vulkan.md.
 */
class GpuStagingMemory {
public:
    /**
     * \brief Makes the staging memory, which has no size until something is written.
     * \param device The GPU device. It outlives the staging memory.
     */
    explicit GpuStagingMemory(GpuDevice& device);

    /**
     * \brief Keeps a copy of some bytes for the commands that are recorded now, which can read it until they are done.
     * \param bytes The bytes to copy.
     * \return Where the copy is.
     */
    [[nodiscard]] GpuStagedBytes Write(std::span<const std::byte> bytes);

    /**
     * \brief Frees what the GPU is done with and nothing used for a while.
     * \param completedSerial The last serial whose commands are done.
     */
    void Trim(uint64_t completedSerial);

#pragma region Getters

    /**
     * \brief Tells how much staging memory the commands being recorded read.
     * \return The size, in bytes.
     */
    [[nodiscard]] std::size_t GetPendingBytes() const;

    /**
     * \brief Tells how large the staging memory is.
     * \return The size of all of it, in bytes.
     */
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
