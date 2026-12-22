// The implementation of the memory allocator (Libs/VulkanMemoryAllocator): it is a single header, and one file has to hold its code.
// The Vulkan functions are the ones the loader exports, which the program is linked to.
#define VMA_STATIC_VULKAN_FUNCTIONS 1
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 0
#define VMA_IMPLEMENTATION

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>
