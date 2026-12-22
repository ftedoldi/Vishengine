#pragma once

#include "Platform/Gpu/VulkanHandles.h"
#include "Platform/Gpu/VulkanInstance.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>

/**
 * \brief A GPU of the computer that can run the engine.
 */
struct ChosenGpu {
    VkPhysicalDevice Handle{};

    /**
     * \brief The family whose queues take graphics and compute commands, and can present to a window when that was
     *  asked.
     */
    uint32_t QueueFamily{};

    VkPhysicalDeviceProperties Properties{};
};

namespace VE::Vulkan {

/**
 * \brief Finds a GPU that can run the engine, a discrete one when there is. Throws when there is none.
 * \param instance The Vulkan instance.
 * \param presentation Whether the GPU must be able to show images in a window.
 * \return The GPU.
 */
[[nodiscard]] ChosenGpu ChooseGpu(VkInstance instance, GpuPresentation presentation);

/**
 * \brief Makes the device of a GPU, with what the engine needs of it, and one queue. Throws when it fails.
 * \param gpu The GPU.
 * \param presentation Whether the device can show images in a window, as it was asked when the GPU was chosen.
 * \return The device, with its owner.
 */
[[nodiscard]] Unique<VkDevice, RootDeleter> MakeDevice(const ChosenGpu& gpu, GpuPresentation presentation);

}
