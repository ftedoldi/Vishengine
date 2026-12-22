#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>

/**
 * \brief A buffer that is bound, or a part of one: which buffer it is, and the storage that it has now.
 */
struct GpuBoundBuffer {
    /**
     * \brief The number that tells the buffer from every other, 0 for no buffer.
     */
    uint64_t Id{0};

    /**
     * \brief The storage of the buffer, or the placeholder while it has none.
     */
    VkBuffer Storage{};

    /**
     * \brief Where the part begins, in bytes from the beginning of the buffer.
     */
    VkDeviceSize Offset{0};

    /**
     * \brief The size of the part, in bytes. VK_WHOLE_SIZE for all that is after the offset.
     */
    VkDeviceSize Range{VK_WHOLE_SIZE};
};
