#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>

/// @brief A buffer as a binding remembers it: its id, which stays, and the storage that it has now.
struct GpuBoundBuffer {
    /// @brief 0 for no buffer.
    uint64_t Id{0};
    /// @brief The placeholder while the buffer has no storage.
    VkBuffer Storage{};
    VkDeviceSize Offset{0};
    VkDeviceSize Range{VK_WHOLE_SIZE};
};
