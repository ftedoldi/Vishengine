#include "VulkanHandles.h"

#include <vulkan/vulkan.h>

namespace VE::Vulkan {

void RootDeleter::operator()(const VkInstance instance) const {
    vkDestroyInstance(instance, nullptr);
}

void RootDeleter::operator()(const VkDevice device) const {
    vkDestroyDevice(device, nullptr);
}

void InstanceDeleter::operator()(const VkDebugUtilsMessengerEXT messenger) const {
    // The function of an extension is not in the loader: it is asked for by name.
    const auto destroy{reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(Instance, "vkDestroyDebugUtilsMessengerEXT"))};
    destroy(Instance, messenger, nullptr);
}

void InstanceDeleter::operator()(const VkSurfaceKHR surface) const {
    vkDestroySurfaceKHR(Instance, surface, nullptr);
}

void DeviceDeleter::operator()(const VkCommandPool pool) const {
    vkDestroyCommandPool(Device, pool, nullptr);
}

void DeviceDeleter::operator()(const VkSemaphore semaphore) const {
    vkDestroySemaphore(Device, semaphore, nullptr);
}

void DeviceDeleter::operator()(const VkQueryPool pool) const {
    vkDestroyQueryPool(Device, pool, nullptr);
}

void DeviceDeleter::operator()(const VkImageView view) const {
    vkDestroyImageView(Device, view, nullptr);
}

void DeviceDeleter::operator()(const VkSampler sampler) const {
    vkDestroySampler(Device, sampler, nullptr);
}

void DeviceDeleter::operator()(const VkShaderModule module) const {
    vkDestroyShaderModule(Device, module, nullptr);
}

void DeviceDeleter::operator()(const VkDescriptorSetLayout layout) const {
    vkDestroyDescriptorSetLayout(Device, layout, nullptr);
}

void DeviceDeleter::operator()(const VkPipelineLayout layout) const {
    vkDestroyPipelineLayout(Device, layout, nullptr);
}

void DeviceDeleter::operator()(const VkPipeline pipeline) const {
    vkDestroyPipeline(Device, pipeline, nullptr);
}

void DeviceDeleter::operator()(const VkSwapchainKHR swapchain) const {
    vkDestroySwapchainKHR(Device, swapchain, nullptr);
}

}
