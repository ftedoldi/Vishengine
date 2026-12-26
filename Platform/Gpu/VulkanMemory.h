#pragma once

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <vk_mem_alloc.h>

#include <cstddef>
#include <cstdint>
#include <memory>

struct GpuImageSpec;

namespace VE::Vulkan {

/**
 * \brief Destroys an allocator.
 */
struct AllocatorDeleter {
    /**
     * \brief Destroys an allocator.
     * \param allocator The allocator to destroy. What it allocated is freed before.
     */
    void operator()(VmaAllocator allocator) const;
};

/**
 * \brief Destroys a buffer or an image, and frees its memory.
 */
struct MemoryDeleter {
    /**
     * \brief The allocator of the memory. Null for an image that something else destroys, like the one of a swapchain.
     */
    VmaAllocator Allocator{};

    VmaAllocation Allocation{};

    /**
     * \brief Destroys a buffer, and frees its memory.
     * \param buffer The buffer to destroy.
     */
    void operator()(VkBuffer buffer) const;

    /**
     * \brief Destroys an image, and frees its memory. It does nothing without an allocator.
     * \param image The image to destroy.
     */
    void operator()(VkImage image) const;
};

/**
 * \brief An allocator with one owner, destroyed with it.
 */
using UniqueAllocator = std::unique_ptr<std::remove_pointer_t<VmaAllocator>, AllocatorDeleter>;

/**
 * \brief An image and its memory, with one owner and destroyed with it. The GPU must be done with it: see
 *  GpuDevice::KeepUntilDone().
 */
using UniqueImage = Unique<VkImage, MemoryDeleter>;

/**
 * \brief Who reaches the memory of a buffer.
 */
enum class MemoryAccess : uint8_t {
    /**
     * \brief Only the GPU.
     */
    Gpu,

    /**
     * \brief The CPU writes it from its start to its end, and the GPU reads it.
     */
    CpuWrites,

    /**
     * \brief The GPU writes it, and the CPU reads it.
     */
    CpuReads,
};

/**
 * \brief A buffer with its memory. One made by default has none.
 */
struct AllocatedBuffer {
    Unique<VkBuffer, MemoryDeleter> Handle{};
    std::size_t Bytes{0};

    /**
     * \brief Where the CPU reaches the memory, null when only the GPU does.
     */
    std::byte* Mapped{nullptr};
};

/**
 * \brief Makes the allocator of the memory of buffers and images. Throws when it fails.
 * \param instance The Vulkan instance. It outlives the allocator.
 * \param physicalDevice The GPU.
 * \param device The Vulkan device of the GPU. It outlives the allocator.
 * \return The allocator, with its owner.
 */
[[nodiscard]] UniqueAllocator MakeAllocator(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device);

/**
 * \brief Makes a buffer with its memory, whose contents are undefined. Throws when it fails.
 * \param allocator The allocator of the memory. It outlives the buffer.
 * \param bytes The size of the buffer, in bytes.
 * \param usage What the buffer is used for, as VkBufferUsageFlags.
 * \param access Who reaches the memory.
 * \return The buffer.
 */
[[nodiscard]] AllocatedBuffer MakeBuffer(VmaAllocator allocator, std::size_t bytes, uint32_t usage, MemoryAccess access);

/**
 * \brief Makes what the CPU wrote in a buffer visible to the commands that are sent after.
 * \param buffer The buffer that the CPU wrote.
 * \param offset Where the written part begins, in bytes from the beginning.
 * \param bytes The size of the written part, in bytes.
 */
void Flush(const AllocatedBuffer& buffer, std::size_t offset, std::size_t bytes);

/**
 * \brief Makes what the GPU wrote in a buffer visible to the CPU. The GPU must be done with the commands that wrote
 *  it.
 * \param buffer The buffer that the GPU wrote.
 * \param offset Where the written part begins, in bytes from the beginning.
 * \param bytes The size of the written part, in bytes.
 */
void Invalidate(const AllocatedBuffer& buffer, std::size_t offset, std::size_t bytes);

/**
 * \brief Tells how many images of the same size an image is made of.
 * \param spec What the image is like.
 * \return 6 for a cube map, or 1.
 */
[[nodiscard]] uint32_t LayersOf(const GpuImageSpec& spec);

/**
 * \brief Makes an image with its memory, whose contents are undefined. Throws when it fails.
 * \param allocator The allocator of the memory. It outlives the image.
 * \param spec What the image is like.
 * \return The image, with its owner.
 */
[[nodiscard]] UniqueImage MakeImage(VmaAllocator allocator, const GpuImageSpec& spec);

/**
 * \brief Makes a view of some levels of an image, one after the other. Throws when it fails.
 * \param device The Vulkan device. It outlives the view.
 * \param image The image to view. It outlives the view.
 * \param spec What the image is like: the view of a cube map has all its sides.
 * \param levels How many levels to view.
 * \param firstLevel The first of them, 0 for the largest one.
 * \return The view, with its owner.
 */
[[nodiscard]] Unique<VkImageView> MakeImageView(VkDevice device, VkImage image, const GpuImageSpec& spec, uint32_t levels, uint32_t firstLevel = 0);

}
