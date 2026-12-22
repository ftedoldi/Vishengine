#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

// A block of GPU memory that the shaders read and write, and the CPU does not touch. OpenGL has it in GlBuffer (Platform/GlBuffer.h):
// the buffer and its memory are one object there, and two in Vulkan.
class Buffer {
public:
    Buffer(const Context& context, VkDeviceSize sizeBytes, VkBufferUsageFlags usage);

    ~Buffer();

    Buffer(const Buffer&) = delete("owns the Vulkan objects");

    Buffer& operator=(const Buffer&) = delete("owns the Vulkan objects");

    Buffer(Buffer&&) = delete("owns the Vulkan objects");

    Buffer& operator=(Buffer&&) = delete("owns the Vulkan objects");

    [[nodiscard]] VkBuffer GetHandle() const;

private:
    const Context& _context;

    VkBuffer _buffer{};

    VkDeviceMemory _memory{};
};
