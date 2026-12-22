#pragma once

#include "Platform/Gpu/VulkanHandles.h"
#include "Platform/Gpu/VulkanInstance.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>

/// @brief A GPU of the computer that can run the engine.
struct ChosenGpu {
    VkPhysicalDevice Handle{};
    /// @brief The family whose queues take graphics and compute commands, and can present to a window when that was asked.
    uint32_t QueueFamily{};
    VkPhysicalDeviceProperties Properties{};
};

namespace VE::Vulkan {

/// @brief The first discrete GPU that can run the engine, else the first other that can. Throws when there is none.
[[nodiscard]] ChosenGpu ChooseGpu(VkInstance instance, GpuPresentation presentation);

/// @brief The device of a GPU, with the extensions and the features that the engine needs, and one queue.
[[nodiscard]] Unique<VkDevice, RootDeleter> MakeDevice(const ChosenGpu& gpu, GpuPresentation presentation);

}
