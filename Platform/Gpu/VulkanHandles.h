#pragma once

#include <vulkan/vulkan_core.h>

#include <memory>
#include <type_traits>

static_assert(sizeof(void*) == 8, "on 32 bits the handles of Vulkan are integers, all of the same type");

namespace VE::Vulkan {

/**
 * \brief Destroys what no other object of Vulkan made.
 */
struct RootDeleter {
    /**
     * \brief Destroys an instance.
     * \param instance The instance to destroy. What it made is destroyed before.
     */
    void operator()(VkInstance instance) const;

    /**
     * \brief Destroys a device.
     * \param device The device to destroy. What it made is destroyed before.
     */
    void operator()(VkDevice device) const;
};

/**
 * \brief Destroys what an instance made.
 */
struct InstanceDeleter {
    VkInstance Instance{};

    /**
     * \brief Destroys what gets the messages of the validation layer.
     * \param messenger The messenger to destroy.
     */
    void operator()(VkDebugUtilsMessengerEXT messenger) const;

    /**
     * \brief Destroys the surface of a window.
     * \param surface The surface to destroy. Its swapchain is destroyed before.
     */
    void operator()(VkSurfaceKHR surface) const;
};

/**
 * \brief Destroys what a device made. The GPU must be done with it.
 */
struct DeviceDeleter {
    VkDevice Device{};

    /**
     * \brief Destroys a pool of command buffers, and its command buffers.
     * \param pool The pool to destroy.
     */
    void operator()(VkCommandPool pool) const;

    /**
     * \brief Destroys a semaphore.
     * \param semaphore The semaphore to destroy.
     */
    void operator()(VkSemaphore semaphore) const;

    /**
     * \brief Destroys a pool of queries.
     * \param pool The pool to destroy.
     */
    void operator()(VkQueryPool pool) const;

    /**
     * \brief Destroys the view of an image.
     * \param view The view to destroy.
     */
    void operator()(VkImageView view) const;

    /**
     * \brief Destroys a sampler.
     * \param sampler The sampler to destroy.
     */
    void operator()(VkSampler sampler) const;

    /**
     * \brief Destroys a compiled shader. The pipelines that were made with it stay good.
     * \param module The shader to destroy.
     */
    void operator()(VkShaderModule module) const;

    /**
     * \brief Destroys a layout of the resources of the shaders.
     * \param layout The layout to destroy.
     */
    void operator()(VkDescriptorSetLayout layout) const;

    /**
     * \brief Destroys a layout of pipelines.
     * \param layout The layout to destroy.
     */
    void operator()(VkPipelineLayout layout) const;

    /**
     * \brief Destroys a pipeline.
     * \param pipeline The pipeline to destroy.
     */
    void operator()(VkPipeline pipeline) const;

    /**
     * \brief Destroys a swapchain, and its images.
     * \param swapchain The swapchain to destroy.
     */
    void operator()(VkSwapchainKHR swapchain) const;
};

/**
 * \brief A handle of Vulkan with one owner, destroyed with it. The GPU must be done with it: see
 *  GpuDevice::KeepUntilDone().
 * \tparam Handle The type of the handle.
 * \tparam Deleter What destroys the handle.
 */
template<typename Handle, typename Deleter = DeviceDeleter>
using Unique = std::unique_ptr<std::remove_pointer_t<Handle>, Deleter>;

}
