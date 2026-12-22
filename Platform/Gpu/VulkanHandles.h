#pragma once

#include <vulkan/vulkan_core.h>

#include <memory>
#include <type_traits>

static_assert(sizeof(void*) == 8, "on 32 bits the handles of Vulkan are integers, all of the same type");

namespace VE::Vulkan {

/// @brief Destroys what no other object of Vulkan made.
struct RootDeleter {
    void operator()(VkInstance instance) const;

    void operator()(VkDevice device) const;
};

/// @brief Destroys what an instance made.
struct InstanceDeleter {
    VkInstance Instance{};

    void operator()(VkDebugUtilsMessengerEXT messenger) const;

    void operator()(VkSurfaceKHR surface) const;
};

/// @brief Destroys what a device made.
struct DeviceDeleter {
    VkDevice Device{};

    void operator()(VkCommandPool pool) const;

    void operator()(VkSemaphore semaphore) const;

    void operator()(VkQueryPool pool) const;

    void operator()(VkImageView view) const;

    void operator()(VkSampler sampler) const;

    void operator()(VkShaderModule module) const;

    void operator()(VkDescriptorSetLayout layout) const;

    void operator()(VkPipelineLayout layout) const;

    void operator()(VkPipeline pipeline) const;

    void operator()(VkSwapchainKHR swapchain) const;
};

/// @brief A handle of Vulkan with one owner, destroyed with it. The GPU must be done with it: see GpuDevice::KeepUntilDone().
template<typename Handle, typename Deleter = DeviceDeleter>
using Unique = std::unique_ptr<std::remove_pointer_t<Handle>, Deleter>;

}
