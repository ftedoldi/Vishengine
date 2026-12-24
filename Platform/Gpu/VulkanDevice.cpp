#include "VulkanDevice.h"

#include "Platform/Gpu/GpuBindings.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/VulkanCalls.h"
#include "Platform/Gpu/VulkanTypes.h"
#include "Shaders/PushConstants.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using VE::Vulkan::Enumerate;

constexpr std::array DeviceExtensions{VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME};

constexpr std::array PresentationExtensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME};

#pragma region Features

// The features that the engine needs, by the struct that has them: what a GPU must have, and what its device is asked for.
// sampleRateShading: a shader that runs for each sample of a texel.
constexpr std::array CoreFeatures{&VkPhysicalDeviceFeatures::multiDrawIndirect, &VkPhysicalDeviceFeatures::drawIndirectFirstInstance,
                                  &VkPhysicalDeviceFeatures::sampleRateShading};

constexpr std::array Vulkan12Features{&VkPhysicalDeviceVulkan12Features::timelineSemaphore};

// The last one is what discard becomes in the shaders: the invocation goes on as a helper, for the derivatives of its neighbours.
constexpr std::array Vulkan13Features{&VkPhysicalDeviceVulkan13Features::synchronization2, &VkPhysicalDeviceVulkan13Features::dynamicRendering,
                                      &VkPhysicalDeviceVulkan13Features::shaderDemoteToHelperInvocation};

// The structs as Vulkan takes them, each with the address of the next: Core is the first of the chain.
struct FeatureChain {
    FeatureChain() {
        Vulkan12.pNext = &Vulkan13;
        Core.pNext = &Vulkan12;
    }

    FeatureChain(const FeatureChain&) = delete("the chain points into it");

    FeatureChain& operator=(const FeatureChain&) = delete("the chain points into it");

    VkPhysicalDeviceVulkan13Features Vulkan13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceVulkan12Features Vulkan12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceFeatures2 Core{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
};

bool HasFeatures(const VkPhysicalDevice device) {
    FeatureChain supported{};
    vkGetPhysicalDeviceFeatures2(device, &supported.Core);
    const auto hasAll{[](const auto& features, const auto& needed) {
        return std::ranges::all_of(needed, [&features](const auto feature) { return features.*feature == VK_TRUE; });
    }};
    return hasAll(supported.Core.features, CoreFeatures) && hasAll(supported.Vulkan12, Vulkan12Features) && hasAll(supported.Vulkan13, Vulkan13Features);
}

// A feature is off until the device is asked for it, also one that the GPU has.
void AskForFeatures(FeatureChain& chain) {
    const auto ask{[](auto& features, const auto& needed) {
        for (const auto feature : needed) {
            features.*feature = VK_TRUE;
        }
    }};
    ask(chain.Core.features, CoreFeatures);
    ask(chain.Vulkan12, Vulkan12Features);
    ask(chain.Vulkan13, Vulkan13Features);
}

#pragma endregion

#pragma region The choice

// A family whose queues take graphics and compute commands, and can present to a window when that is needed.
std::optional<uint32_t> FindQueueFamily(const VkInstance instance, const VkPhysicalDevice device, const GpuPresentation presentation) {
    const auto families{Enumerate<VkQueueFamilyProperties>("vkGetPhysicalDeviceQueueFamilyProperties", vkGetPhysicalDeviceQueueFamilyProperties, device)};
    constexpr VkQueueFlags required{VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT};
    for (uint32_t index{0}; index < families.size(); ++index) {
        const bool canPresent{presentation == GpuPresentation::None || glfwGetPhysicalDevicePresentationSupport(instance, device, index) == GLFW_TRUE};
        if ((families[index].queueFlags & required) == required && canPresent) {
            return index;
        }
    }
    return std::nullopt;
}

std::vector<const char*> ExtensionsFor(const GpuPresentation presentation) {
    std::vector<const char*> extensions{DeviceExtensions.begin(), DeviceExtensions.end()};
    if (presentation == GpuPresentation::Window) {
        extensions.append_range(PresentationExtensions);
    }
    return extensions;
}

bool HasExtensions(const VkPhysicalDevice device, const std::span<const char* const> wanted) {
    const auto available{Enumerate<VkExtensionProperties>("vkEnumerateDeviceExtensionProperties", vkEnumerateDeviceExtensionProperties, device, nullptr)};
    return std::ranges::all_of(wanted, [&available](const std::string_view name) {
        return std::ranges::any_of(available, [name](const VkExtensionProperties& extension) { return extension.extensionName == name; });
    });
}

// Whether the depth of the scene can be drawn on, and read by the shaders with the linear filter of the shadows: Vulkan does not ask
// every GPU for it.
bool HasDepthFormat(const VkPhysicalDevice device) {
    constexpr VkFormatFeatureFlags needed{VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                                          VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT};
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(device, VE::Vulkan::ToVulkan(GpuFormat::Depth32), &properties);
    return (properties.optimalTilingFeatures & needed) == needed;
}

// What the engine can use of a GPU. None when it cannot run the engine.
std::optional<ChosenGpu> Examine(const VkInstance instance, const VkPhysicalDevice device, const GpuPresentation presentation) {
    ChosenGpu gpu{.Handle = device};
    vkGetPhysicalDeviceProperties(device, &gpu.Properties);
    const std::optional<uint32_t> queueFamily{FindQueueFamily(instance, device, presentation)};
    if (!queueFamily || gpu.Properties.apiVersion < VK_API_VERSION_1_3 || !HasExtensions(device, ExtensionsFor(presentation)) || !HasFeatures(device) ||
        !HasDepthFormat(device) || gpu.Properties.limits.maxPushConstantsSize < VE::PushConstants::MaxBytes ||
        gpu.Properties.limits.maxPerStageDescriptorStorageBuffers < VE::Bindings::StorageBufferCount) {
        return std::nullopt;
    }
    gpu.QueueFamily = *queueFamily;
    return gpu;
}

#pragma endregion

}

ChosenGpu VE::Vulkan::ChooseGpu(const VkInstance instance, const GpuPresentation presentation) {
    std::optional<ChosenGpu> chosen{};
    for (const VkPhysicalDevice device : Enumerate<VkPhysicalDevice>("vkEnumeratePhysicalDevices", vkEnumeratePhysicalDevices, instance)) {
        const std::optional<ChosenGpu> gpu{Examine(instance, device, presentation)};
        if (gpu && gpu->Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            return *gpu;
        }
        chosen = chosen ? chosen : gpu;
    }
    if (!chosen) {
        throw std::runtime_error("No GPU can run the engine: it needs Vulkan 1.3, push descriptors, timeline semaphores, dynamic rendering, "
                                 "synchronization2, demote to helper invocation, multi draw indirect, a 32-bit depth format that is drawn on and "
                                 "filtered, and a queue for graphics and compute (and for presenting)");
    }
    return *chosen;
}

VE::Vulkan::Unique<VkDevice, VE::Vulkan::RootDeleter> VE::Vulkan::MakeDevice(const ChosenGpu& gpu, const GpuPresentation presentation) {
    constexpr float priority{1.0f};
    const VkDeviceQueueCreateInfo queueInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = gpu.QueueFamily,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };
    FeatureChain features{};
    AskForFeatures(features);
    const std::vector<const char*> extensions{ExtensionsFor(presentation)};
    const VkDeviceCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features.Core,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queueInfo,
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    VkDevice device{};
    Check(vkCreateDevice(gpu.Handle, &info, nullptr, &device), "vkCreateDevice");
    return Unique<VkDevice, RootDeleter>{device};
}
