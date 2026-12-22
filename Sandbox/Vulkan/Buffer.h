#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

/**
 * \brief A block of memory of the GPU that the shaders read and write. The CPU does not reach it.
 */
class Buffer {
public:
    /**
     * \brief Makes a buffer whose contents are undefined. It throws when it cannot be made.
     * \param context The device that the buffer is of. It outlives the buffer.
     * \param sizeBytes The size of the buffer, in bytes.
     * \param usage What the buffer is used for.
     */
    Buffer(const Context& context, VkDeviceSize sizeBytes, VkBufferUsageFlags usage);

    ~Buffer();

    Buffer(const Buffer&) = delete("owns the Vulkan objects");

    Buffer& operator=(const Buffer&) = delete("owns the Vulkan objects");

    Buffer(Buffer&&) = delete("owns the Vulkan objects");

    Buffer& operator=(Buffer&&) = delete("owns the Vulkan objects");

    /**
     * \brief Gives the Vulkan buffer.
     * \return The handle. It is valid as long as the object.
     */
    [[nodiscard]] VkBuffer GetHandle() const;

private:
    const Context& _context;

    VkBuffer _buffer{};

    VkDeviceMemory _memory{};
};
