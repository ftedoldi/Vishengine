#include "GpuDevice.h"

#include "Core/Log.h"
#include "Platform/Environment.h"
#include "Platform/GpuBindings.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuConstants.h"
#include "Platform/GpuStagingMemory.h"
#include "Platform/RenderFormats.h"
#include "Platform/VulkanCheck.h"
#include "Platform/VulkanTypes.h"
#include "Shaders/PushConstants.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>
#include <vk_mem_alloc.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using VE::Vulkan::Check;

constexpr const char* ValidationLayer{"VK_LAYER_KHRONOS_validation"};

// The build type is only known as a macro: a debug build is one that keeps its asserts.
#if defined(NDEBUG)
constexpr bool IsDebugBuild{false};
#else
constexpr bool IsDebugBuild{true};
#endif

constexpr std::array DeviceExtensions{VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME};

constexpr std::array PresentationExtensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME};

using VE::Bindings::BindingCount;

struct ChosenDevice {
    VkPhysicalDevice Device{};
    uint32_t QueueFamily{};
};

#pragma region The instance and its debug messenger

VKAPI_ATTR VkBool32 VKAPI_CALL DebugCallback(const VkDebugUtilsMessageSeverityFlagBitsEXT severity, const VkDebugUtilsMessageTypeFlagsEXT,
                                             const VkDebugUtilsMessengerCallbackDataEXT* const data, void* const) {
    // What the loader says is about how Vulkan is installed on the computer (an SDK that was only unpacked has no registry entries): not a
    // warning of the engine.
    if (data->pMessageIdName != nullptr && std::string_view{data->pMessageIdName} == "Loader Message" && severity < VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        Log::Info("Vulkan loader: {}", data->pMessage);
    } else if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        Log::Error("Vulkan: {}", data->pMessage);
    } else {
        Log::Warning("Vulkan: {}", data->pMessage);
    }
    // False: the call that caused the message goes on.
    return VK_FALSE;
}

VkDebugUtilsMessengerCreateInfoEXT MessengerInfo() {
    return {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = DebugCallback,
    };
}

// An SDK that is only unpacked registered no validation layer: the loader is told where it is.
void AddLayerPath() {
    const std::string layerDirectory{VULKAN_LAYER_DIRECTORY};
    if (!layerDirectory.empty() && std::getenv("VK_ADD_LAYER_PATH") == nullptr) {
        VE::Environment::Set("VK_ADD_LAYER_PATH", layerDirectory);
    }
}

bool HasLayer(const std::string_view name) {
    uint32_t count{};
    Check(vkEnumerateInstanceLayerProperties(&count, nullptr), "vkEnumerateInstanceLayerProperties");
    std::vector<VkLayerProperties> layers(count);
    Check(vkEnumerateInstanceLayerProperties(&count, layers.data()), "vkEnumerateInstanceLayerProperties");
    return std::ranges::any_of(layers, [name](const VkLayerProperties& layer) { return layer.layerName == name; });
}

// In a debug build unless VISHENGINE_VULKAN_VALIDATION is 0, in a release one only when it is 1: the layer slows the CPU a lot, and
// who runs the program is not who checks it. And only if the layer is there.
bool UseValidation() {
    const char* const value{std::getenv("VISHENGINE_VULKAN_VALIDATION")};
    const std::string_view asked{value != nullptr ? value : ""};
    if (IsDebugBuild ? asked == "0" : asked != "1") {
        return false;
    }
    AddLayerPath();
    if (!HasLayer(ValidationLayer)) {
        Log::Warning("{} not found: nothing checks the Vulkan calls", ValidationLayer);
        return false;
    }
    return true;
}

VkInstance CreateInstance(const bool canPresent, const bool hasValidation) {
    constexpr VkApplicationInfo application{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Vishengine",
        .applicationVersion = VK_MAKE_API_VERSION(0, 0, 1, 0),
        .pEngineName = "Vishengine",
        .engineVersion = VK_MAKE_API_VERSION(0, 0, 1, 0),
        .apiVersion = VK_API_VERSION_1_3,
    };

    std::vector<const char*> extensions{};
    if (canPresent) {
        // What the window system needs to show images in a window: GLFW knows which.
        uint32_t windowExtensionCount{};
        const char* const* const windowExtensions{glfwGetRequiredInstanceExtensions(&windowExtensionCount)};
        if (windowExtensions == nullptr) {
            throw std::runtime_error("GLFW cannot find the Vulkan loader (vulkan-1.dll)");
        }
        extensions.assign(windowExtensions, windowExtensions + windowExtensionCount);
    }
    if (hasValidation) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        extensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
    }

    // Chained to the instance, the messenger also reports the problems of vkCreateInstance and vkDestroyInstance.
    const VkDebugUtilsMessengerCreateInfoEXT messengerInfo{MessengerInfo()};
    // Synchronization validation finds the barriers that are missing, which the layer does not look for by default.
    constexpr std::array enabledFeatures{VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT};
    const VkValidationFeaturesEXT validationFeatures{
        .sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT,
        .pNext = &messengerInfo,
        .enabledValidationFeatureCount = static_cast<uint32_t>(enabledFeatures.size()),
        .pEnabledValidationFeatures = enabledFeatures.data(),
    };
    constexpr std::array layers{ValidationLayer};
    const VkInstanceCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = hasValidation ? &validationFeatures : nullptr,
        .pApplicationInfo = &application,
        .enabledLayerCount = hasValidation ? static_cast<uint32_t>(layers.size()) : 0,
        .ppEnabledLayerNames = layers.data(),
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };

    VkInstance instance{};
    Check(vkCreateInstance(&info, nullptr, &instance), "vkCreateInstance");
    return instance;
}

// The functions of an extension are not in the loader: they are asked for by name.
VkDebugUtilsMessengerEXT CreateMessenger(const VkInstance instance) {
    const auto create{reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"))};
    const VkDebugUtilsMessengerCreateInfoEXT info{MessengerInfo()};
    VkDebugUtilsMessengerEXT messenger{};
    Check(create(instance, &info, nullptr, &messenger), "vkCreateDebugUtilsMessengerEXT");
    return messenger;
}

void DestroyMessenger(const VkInstance instance, const VkDebugUtilsMessengerEXT messenger) {
    const auto destroy{reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"))};
    destroy(instance, messenger, nullptr);
}

#pragma endregion

#pragma region The GPU

// A family whose queues take graphics and compute commands, and can present to a window when that is needed.
std::optional<uint32_t> FindQueueFamily(const VkInstance instance, const VkPhysicalDevice device, const bool canPresent) {
    uint32_t count{};
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());
    constexpr VkQueueFlags required{VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT};
    for (uint32_t index{0}; index < count; ++index) {
        if ((families[index].queueFlags & required) == required && (!canPresent || glfwGetPhysicalDevicePresentationSupport(instance, device, index) == GLFW_TRUE)) {
            return index;
        }
    }
    return std::nullopt;
}

bool HasExtensions(const VkPhysicalDevice device, const std::span<const char* const> wanted) {
    uint32_t count{};
    Check(vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr), "vkEnumerateDeviceExtensionProperties");
    std::vector<VkExtensionProperties> available(count);
    Check(vkEnumerateDeviceExtensionProperties(device, nullptr, &count, available.data()), "vkEnumerateDeviceExtensionProperties");
    return std::ranges::all_of(wanted, [&available](const std::string_view name) {
        return std::ranges::any_of(available, [name](const VkExtensionProperties& extension) { return extension.extensionName == name; });
    });
}

// What the engine asks of a device, and so what it needs the GPU to have.
struct Features {
    VkPhysicalDeviceVulkan13Features Vulkan13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceVulkan12Features Vulkan12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceFeatures2 Core{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};

    Features() {
        Vulkan12.pNext = &Vulkan13;
        Core.pNext = &Vulkan12;
    }

    // The first member of a chain: what vkGetPhysicalDeviceFeatures2 fills, and vkCreateDevice takes.
    Features(const Features&) = delete("the chain points into it");

    Features& operator=(const Features&) = delete("the chain points into it");

    // Whether what is asked for is what the GPU has.
    [[nodiscard]] bool IsComplete() const {
        return Vulkan13.synchronization2 == VK_TRUE && Vulkan13.dynamicRendering == VK_TRUE && Vulkan13.shaderDemoteToHelperInvocation == VK_TRUE &&
               Vulkan12.timelineSemaphore == VK_TRUE && Core.features.multiDrawIndirect == VK_TRUE && Core.features.drawIndirectFirstInstance == VK_TRUE;
    }
};

// Whether the depth of the scene can be drawn on, and read by the shaders with the linear filter of the shadows: Vulkan does not ask
// every GPU for it.
bool HasDepthFormat(const VkPhysicalDevice device) {
    constexpr VkFormatFeatureFlags needed{VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                                          VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT};
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(device, VE::Vulkan::ToVulkan(VE::RenderFormats::Depth), &properties);
    return (properties.optimalTilingFeatures & needed) == needed;
}

bool CanRunTheEngine(const VkInstance instance, const VkPhysicalDevice device, const bool canPresent) {
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device, &properties);
    Features supported{};
    vkGetPhysicalDeviceFeatures2(device, &supported.Core);
    return properties.apiVersion >= VK_API_VERSION_1_3 && FindQueueFamily(instance, device, canPresent) && HasExtensions(device, DeviceExtensions) &&
           (!canPresent || HasExtensions(device, PresentationExtensions)) && supported.IsComplete() && HasDepthFormat(device) &&
           properties.limits.maxPushConstantsSize >= VE::PushConstants::MaxBytes &&
           properties.limits.maxPerStageDescriptorStorageBuffers >= VE::Bindings::StorageBufferCount;
}

// The first discrete GPU that can run the engine, else the first other that can.
ChosenDevice ChoosePhysicalDevice(const VkInstance instance, const bool canPresent) {
    uint32_t count{};
    Check(vkEnumeratePhysicalDevices(instance, &count, nullptr), "vkEnumeratePhysicalDevices");
    std::vector<VkPhysicalDevice> devices(count);
    Check(vkEnumeratePhysicalDevices(instance, &count, devices.data()), "vkEnumeratePhysicalDevices");

    std::optional<ChosenDevice> chosen;
    bool isChosenDiscrete{false};
    for (const VkPhysicalDevice device : devices) {
        if (!CanRunTheEngine(instance, device, canPresent)) {
            continue;
        }
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(device, &properties);
        const bool isDiscrete{properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU};
        if (!chosen || (isDiscrete && !isChosenDiscrete)) {
            chosen = ChosenDevice{.Device = device, .QueueFamily = *FindQueueFamily(instance, device, canPresent)};
            isChosenDiscrete = isDiscrete;
        }
    }
    if (!chosen) {
        throw std::runtime_error("No GPU can run the engine: it needs Vulkan 1.3, push descriptors, timeline semaphores, dynamic rendering, "
                                 "synchronization2, demote to helper invocation, multi draw indirect, a 32-bit depth format that is drawn on and "
                                 "filtered, and a queue for graphics and compute (and for presenting)");
    }
    return *chosen;
}

VkDevice CreateDevice(const VkPhysicalDevice physicalDevice, const uint32_t queueFamily, const bool canPresent) {
    constexpr float priority{1.0f};
    const VkDeviceQueueCreateInfo queueInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = queueFamily,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };

    // A feature is off until the device is asked for it, also one that the GPU has.
    Features features{};
    features.Vulkan13.synchronization2 = VK_TRUE;
    features.Vulkan13.dynamicRendering = VK_TRUE;
    // What discard becomes in the shaders: the invocation goes on as a helper, so that the derivatives of its neighbours stay right.
    features.Vulkan13.shaderDemoteToHelperInvocation = VK_TRUE;
    features.Vulkan12.timelineSemaphore = VK_TRUE;
    features.Core.features.multiDrawIndirect = VK_TRUE;
    features.Core.features.drawIndirectFirstInstance = VK_TRUE;

    std::vector<const char*> extensions{DeviceExtensions.begin(), DeviceExtensions.end()};
    if (canPresent) {
        extensions.insert(extensions.end(), PresentationExtensions.begin(), PresentationExtensions.end());
    }
    const VkDeviceCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features.Core,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queueInfo,
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };

    VkDevice device{};
    Check(vkCreateDevice(physicalDevice, &info, nullptr, &device), "vkCreateDevice");
    return device;
}

#pragma endregion

VmaAllocator CreateAllocator(const VkInstance instance, const VkPhysicalDevice physicalDevice, const VkDevice device) {
    const VmaAllocatorCreateInfo info{
        .physicalDevice = physicalDevice,
        .device = device,
        .instance = instance,
        .vulkanApiVersion = VK_API_VERSION_1_3,
    };
    VmaAllocator allocator{};
    Check(vmaCreateAllocator(&info, &allocator), "vmaCreateAllocator");
    return allocator;
}

// A timeline semaphore starts at 0 and only goes up: it counts the submissions that the GPU has finished.
VkSemaphore CreateTimelineSemaphore(const VkDevice device) {
    constexpr VkSemaphoreTypeCreateInfo typeInfo{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
        .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
        .initialValue = 0,
    };
    const VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &typeInfo};
    VkSemaphore semaphore{};
    Check(vkCreateSemaphore(device, &info, nullptr, &semaphore), "vkCreateSemaphore");
    return semaphore;
}

// The one list of resources of every pipeline: a number for each, from Bindings.h. Pushed in the command buffer, as glBindBufferBase did.
VkDescriptorSetLayout CreateDescriptorSetLayout(const VkDevice device) {
    constexpr VkShaderStageFlags stages{VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT};
    std::array<VkDescriptorSetLayoutBinding, BindingCount> bindings{};
    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        bindings[binding] = {.binding = binding, .descriptorType = VE::Vulkan::DescriptorTypeOf(binding), .descriptorCount = 1, .stageFlags = stages};
    }
    const VkDescriptorSetLayoutCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };
    VkDescriptorSetLayout layout{};
    Check(vkCreateDescriptorSetLayout(device, &info, nullptr, &layout), "vkCreateDescriptorSetLayout");
    return layout;
}

VkPipelineLayout CreatePipelineLayout(const VkDevice device, const VkDescriptorSetLayout descriptorSetLayout) {
    constexpr VkPushConstantRange pushConstants{
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        .offset = 0,
        .size = VE::PushConstants::MaxBytes,
    };
    const VkPipelineLayoutCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &descriptorSetLayout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &pushConstants,
    };
    VkPipelineLayout layout{};
    Check(vkCreatePipelineLayout(device, &info, nullptr, &layout), "vkCreatePipelineLayout");
    return layout;
}

}

GpuDevice::GpuDevice(const bool canPresent) {
    const bool hasValidation{UseValidation()};
    _instance = CreateInstance(canPresent, hasValidation);
    if (hasValidation) {
        _messenger = CreateMessenger(_instance);
    }
    const ChosenDevice chosen{ChoosePhysicalDevice(_instance, canPresent)};
    _physicalDevice = chosen.Device;
    _queueFamily = chosen.QueueFamily;
    vkGetPhysicalDeviceProperties(_physicalDevice, &_properties);
    _device = CreateDevice(_physicalDevice, _queueFamily, canPresent);
    vkGetDeviceQueue(_device, _queueFamily, 0, &_queue);
    _allocator = CreateAllocator(_instance, _physicalDevice, _device);
    _timeline = CreateTimelineSemaphore(_device);

    const VkCommandPoolCreateInfo poolInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = _queueFamily,
    };
    Check(vkCreateCommandPool(_device, &poolInfo, nullptr, &_commandPool), "vkCreateCommandPool");

    _descriptorSetLayout = CreateDescriptorSetLayout(_device);
    _pipelineLayout = CreatePipelineLayout(_device, _descriptorSetLayout);
    _pushDescriptorFunction = reinterpret_cast<PFN_vkCmdPushDescriptorSetKHR>(vkGetDeviceProcAddr(_device, "vkCmdPushDescriptorSetKHR"));

    _staging = std::make_unique<GpuStagingMemory>(*this);
    _commands = std::make_unique<GpuCommands>(*this, *_staging);
    Log::Info("Vulkan {}.{}.{} on {}{}", VK_API_VERSION_MAJOR(_properties.apiVersion), VK_API_VERSION_MINOR(_properties.apiVersion),
              VK_API_VERSION_PATCH(_properties.apiVersion), _properties.deviceName, hasValidation ? ", with validation" : "");
}

GpuDevice::~GpuDevice() {
    // A constructor that threw leaves the rest to the end of the program.
    vkDeviceWaitIdle(_device);
    _commands.reset();
    _staging.reset();
    for (auto& retired : _retired) {
        retired.Destroy();
    }
    _retired.clear();
    for (const auto& [description, sampler] : _samplers) {
        vkDestroySampler(_device, sampler.GetHandle(), nullptr);
    }
    vkDestroyPipelineLayout(_device, _pipelineLayout, nullptr);
    vkDestroyDescriptorSetLayout(_device, _descriptorSetLayout, nullptr);
    vkDestroyCommandPool(_device, _commandPool, nullptr);
    vkDestroySemaphore(_device, _timeline, nullptr);
    vmaDestroyAllocator(_allocator);
    vkDestroyDevice(_device, nullptr);
    if (_messenger != VK_NULL_HANDLE) {
        DestroyMessenger(_instance, _messenger);
    }
    vkDestroyInstance(_instance, nullptr);
}

#pragma region Commands

GpuCommands& GpuDevice::GetCommands() {
    return *_commands;
}

VkCommandBuffer GpuDevice::GetCommandBuffer() {
    if (_openCommandBuffer == VK_NULL_HANDLE) {
        _openCommandBuffer = _acquireCommandBuffer();
        constexpr VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        Check(vkBeginCommandBuffer(_openCommandBuffer, &beginInfo), "vkBeginCommandBuffer");
    }
    return _openCommandBuffer;
}

uint64_t GpuDevice::Submit(const VkSemaphore signalWhenDone) {
    // What the recorder has open on a render target is recorded first: nothing can follow in this command buffer.
    _commands->EndRendering();
    const VkCommandBuffer commandBuffer{std::exchange(_openCommandBuffer, VkCommandBuffer{})};
    if (commandBuffer != VK_NULL_HANDLE) {
        Check(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
    }
    const uint64_t serial{_nextSerial++};

    // The timeline counts this submission, and what presents an image waits for the other.
    const std::array<VkSemaphoreSubmitInfo, 2> signals{{
        {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = _timeline, .value = serial, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT},
        {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = signalWhenDone, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT},
    }};
    const VkCommandBufferSubmitInfo commandBufferInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = commandBuffer};
    const VkSubmitInfo2 info{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = static_cast<uint32_t>(_imageWaits.size()),
        .pWaitSemaphoreInfos = _imageWaits.data(),
        .commandBufferInfoCount = commandBuffer != VK_NULL_HANDLE ? 1u : 0u,
        .pCommandBufferInfos = &commandBufferInfo,
        .signalSemaphoreInfoCount = signalWhenDone != VK_NULL_HANDLE ? 2u : 1u,
        .pSignalSemaphoreInfos = signals.data(),
    };
    Check(vkQueueSubmit2(_queue, 1, &info, VK_NULL_HANDLE), "vkQueueSubmit2");
    _imageWaits.clear();

    if (commandBuffer != VK_NULL_HANDLE) {
        _sentCommandBuffers.push_back({commandBuffer, serial});
    }
    return serial;
}

void GpuDevice::WaitForImage(const VkSemaphore imageAvailable) {
    _imageWaits.push_back({.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = imageAvailable, .stageMask = VE::Gpu::ImageFirstUseStages});
}

void GpuDevice::FlushAndWait() {
    WaitFor(Submit());
    CollectGarbage();
}

void GpuDevice::WaitIdle() noexcept {
    try {
        FlushAndWait();
    } catch (const std::exception& exception) {
        // Nothing more can be done with the device: what is destroyed next is destroyed all the same.
        Log::Error("The GPU could not be waited for: {}", exception.what());
    }
    // The timeline counts the submissions, and presenting an image is not one. See "Second review" in Docs/Vulkan.md.
    vkDeviceWaitIdle(_device);
}

#pragma endregion

#pragma region Time

uint64_t GpuDevice::GetCurrentSerial() const {
    return _nextSerial;
}

uint64_t GpuDevice::GetCompletedSerial() const {
    uint64_t value{};
    Check(vkGetSemaphoreCounterValue(_device, _timeline, &value), "vkGetSemaphoreCounterValue");
    return value;
}

bool GpuDevice::IsComplete(const uint64_t serial) const {
    return GetCompletedSerial() >= serial;
}

void GpuDevice::WaitFor(const uint64_t serial) {
    assert(serial <= _nextSerial && "a serial that no commands have yet is never done");
    // What is still recorded is never done: it is sent first.
    if (serial == _nextSerial) {
        Submit();
    }
    const VkSemaphoreWaitInfo info{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
        .semaphoreCount = 1,
        .pSemaphores = &_timeline,
        .pValues = &serial,
    };
    Check(vkWaitSemaphores(_device, &info, std::numeric_limits<uint64_t>::max()), "vkWaitSemaphores");
}

#pragma endregion

#pragma region Frames

void GpuDevice::BeginFrame() {
    // The frame that used this slot, two before: its commands are done, and what it used can be used again.
    WaitFor(_frameSerials[_frameIndex]);
    CollectGarbage();
}

uint64_t GpuDevice::EndFrame(const VkSemaphore signalWhenDone) {
    const uint64_t serial{Submit(signalWhenDone)};
    _frameSerials[_frameIndex] = serial;
    _frameIndex = (_frameIndex + 1) % VE::Gpu::FramesInFlight;
    return serial;
}

#pragma endregion

GpuSampler GpuDevice::GetSampler(const GpuSamplerDesc& description) {
    if (const auto found{std::ranges::find(_samplers, description, &std::pair<GpuSamplerDesc, GpuSampler>::first)}; found != _samplers.end()) {
        return found->second;
    }
    using VE::Vulkan::ToVulkan;
    const VkSamplerCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = ToVulkan(description.MagFilter),
        .minFilter = ToVulkan(description.MinFilter),
        .mipmapMode = VE::Vulkan::ToMipmapMode(description.MipmapFilter),
        .addressModeU = ToVulkan(description.WrapU),
        .addressModeV = ToVulkan(description.WrapV),
        .addressModeW = ToVulkan(description.WrapV),
        .compareEnable = description.Compare ? VK_TRUE : VK_FALSE,
        .compareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
        .minLod = 0.f,
        .maxLod = description.UsesMipmaps ? VK_LOD_CLAMP_NONE : 0.f,
        .borderColor = ToVulkan(description.Border),
    };
    VkSampler sampler{};
    Check(vkCreateSampler(_device, &info, nullptr, &sampler), "vkCreateSampler");
    return _samplers.emplace_back(description, GpuSampler{sampler}).second;
}

uint64_t GpuDevice::MakeId() {
    return ++_lastId;
}

void GpuDevice::Retire(std::move_only_function<void()> destroy) {
    _retired.push_back({.Serial = _nextSerial, .Destroy = std::move(destroy)});
}

void GpuDevice::CollectGarbage() {
    const uint64_t completed{GetCompletedSerial()};
    // Both lists are in the order of their serials: what is done comes first.
    const auto firstPending{std::ranges::upper_bound(_retired, completed, {}, &Retired::Serial)};
    std::ranges::for_each(_retired.begin(), firstPending, [](Retired& retired) { retired.Destroy(); });
    _retired.erase(_retired.begin(), firstPending);

    const auto firstRunning{std::ranges::upper_bound(_sentCommandBuffers, completed, {}, &SentCommandBuffer::Serial)};
    std::ranges::transform(_sentCommandBuffers.begin(), firstRunning, std::back_inserter(_freeCommandBuffers), &SentCommandBuffer::CommandBuffer);
    _sentCommandBuffers.erase(_sentCommandBuffers.begin(), firstRunning);
    _staging->Trim(completed);
}

#pragma region Getters

VkInstance GpuDevice::GetInstance() const {
    return _instance;
}

VkPhysicalDevice GpuDevice::GetPhysicalDevice() const {
    return _physicalDevice;
}

VkDevice GpuDevice::GetDevice() const {
    return _device;
}

VkQueue GpuDevice::GetQueue() const {
    return _queue;
}

uint32_t GpuDevice::GetQueueFamily() const {
    return _queueFamily;
}

VmaAllocator_T* GpuDevice::GetAllocator() const {
    return _allocator;
}

const VkPhysicalDeviceProperties& GpuDevice::GetProperties() const {
    return _properties;
}

VkPipelineLayout GpuDevice::GetPipelineLayout() const {
    return _pipelineLayout;
}

PFN_vkCmdPushDescriptorSetKHR GpuDevice::GetPushDescriptorFunction() const {
    return _pushDescriptorFunction;
}

#pragma endregion

VkCommandBuffer GpuDevice::_acquireCommandBuffer() {
    if (_freeCommandBuffers.empty()) {
        const VkCommandBufferAllocateInfo allocateInfo{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = _commandPool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };
        VkCommandBuffer commandBuffer{};
        Check(vkAllocateCommandBuffers(_device, &allocateInfo, &commandBuffer), "vkAllocateCommandBuffers");
        return commandBuffer;
    }
    const VkCommandBuffer commandBuffer{_freeCommandBuffers.back()};
    _freeCommandBuffers.pop_back();
    Check(vkResetCommandBuffer(commandBuffer, 0), "vkResetCommandBuffer");
    return commandBuffer;
}
