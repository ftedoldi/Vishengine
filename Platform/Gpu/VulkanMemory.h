#pragma once

#include "Platform/Gpu/VulkanForward.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <cstddef>
#include <cstdint>
#include <memory>

enum class GpuFormat : uint8_t;
struct GpuImageSpec;

namespace VE::Vulkan {

struct AllocatorDeleter {
    void operator()(VmaAllocator allocator) const;
};

/// @brief Destroys a buffer or an image, and frees its memory.
struct MemoryDeleter {
    /// @brief Null for what something else destroys, like the image of a swapchain.
    VmaAllocator Allocator{};
    VmaAllocation Allocation{};

    void operator()(VkBuffer buffer) const;

    void operator()(VkImage image) const;
};

using UniqueAllocator = std::unique_ptr<std::remove_pointer_t<VmaAllocator>, AllocatorDeleter>;

using UniqueImage = Unique<VkImage, MemoryDeleter>;

/// @brief Who reaches the memory of a buffer.
enum class MemoryAccess : uint8_t {
    /// @brief Only the GPU.
    Gpu,
    /// @brief The CPU writes it from its start to its end, and the GPU reads it.
    CpuWrites,
    /// @brief The GPU writes it, and the CPU reads it.
    CpuReads,
};

/// @brief A buffer with its memory. One made by default has none.
struct AllocatedBuffer {
    Unique<VkBuffer, MemoryDeleter> Handle{};
    std::size_t Bytes{0};
    /// @brief Where the CPU reaches it. Null when only the GPU does.
    std::byte* Mapped{nullptr};
};

[[nodiscard]] UniqueAllocator MakeAllocator(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device);

/// @param usage VkBufferUsageFlags.
[[nodiscard]] AllocatedBuffer MakeBuffer(VmaAllocator allocator, std::size_t bytes, uint32_t usage, MemoryAccess access);

/// @brief What the CPU wrote is there for the commands that are sent after.
void Flush(const AllocatedBuffer& buffer, std::size_t offset, std::size_t bytes);

/// @brief What the GPU wrote is there for the CPU.
/// @pre The GPU is done with the commands that wrote it.
void Invalidate(const AllocatedBuffer& buffer, std::size_t offset, std::size_t bytes);

[[nodiscard]] UniqueImage MakeImage(VmaAllocator allocator, const GpuImageSpec& spec);

/// @brief A view of all the levels of a 2D image.
[[nodiscard]] Unique<VkImageView> MakeImageView(VkDevice device, VkImage image, GpuFormat format, uint32_t levels);

}
