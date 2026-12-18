#include "Buffer.h"

#include "Check.h"
#include "Context.h"

#include <stdexcept>

namespace {

// The GPU has several kinds of memory (its own, the CPU's, ...). Of the ones that the buffer can be in, the first with the properties.
uint32_t FindMemoryType(const VkPhysicalDevice physicalDevice, const uint32_t allowedTypes, const VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memory{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memory);
    for (uint32_t type{0}; type < memory.memoryTypeCount; ++type) {
        if ((allowedTypes & (1u << type)) != 0 && (memory.memoryTypes[type].propertyFlags & properties) == properties) {
            return type;
        }
    }
    throw std::runtime_error("No kind of memory fits the buffer");
}

}

Buffer::Buffer(const Context& context, const VkDeviceSize sizeBytes, const VkBufferUsageFlags usage) : _context{context} {
    const VkDevice device{_context.GetDevice()};

    // The buffer says how big it is and what it is used for. It has no memory yet.
    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = sizeBytes,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    Check(vkCreateBuffer(device, &bufferInfo, nullptr, &_buffer), "vkCreateBuffer");

    // Memory in the GPU itself: the fastest for it, and one that the CPU cannot map.
    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device, _buffer, &requirements);
    const VkMemoryAllocateInfo allocateInfo{
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = requirements.size,
        .memoryTypeIndex = FindMemoryType(_context.GetPhysicalDevice(), requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
    };
    Check(vkAllocateMemory(device, &allocateInfo, nullptr, &_memory), "vkAllocateMemory");
    Check(vkBindBufferMemory(device, _buffer, _memory, 0), "vkBindBufferMemory");
}

Buffer::~Buffer() {
    vkDestroyBuffer(_context.GetDevice(), _buffer, nullptr);
    vkFreeMemory(_context.GetDevice(), _memory, nullptr);
}

VkBuffer Buffer::GetHandle() const {
    return _buffer;
}
