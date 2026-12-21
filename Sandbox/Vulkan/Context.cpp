#include "Context.h"

#include "Check.h"
#include "Core/Log.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

constexpr const char* ValidationLayer{"VK_LAYER_KHRONOS_validation"};

// Push descriptors: the resources of a shader are given in the command buffer, as glBindBufferBase does.
constexpr std::array DeviceExtensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME};

struct ChosenDevice {
    VkPhysicalDevice device{};
    uint32_t queueFamily{};
};

#pragma region The instance and its debug messenger

VKAPI_ATTR VkBool32 VKAPI_CALL DebugCallback(const VkDebugUtilsMessageSeverityFlagBitsEXT severity, const VkDebugUtilsMessageTypeFlagsEXT,
                                             const VkDebugUtilsMessengerCallbackDataEXT* const data, void* const) {
    if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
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

bool HasLayer(const std::string_view name) {
    uint32_t count{};
    Check(vkEnumerateInstanceLayerProperties(&count, nullptr), "vkEnumerateInstanceLayerProperties");
    std::vector<VkLayerProperties> layers(count);
    Check(vkEnumerateInstanceLayerProperties(&count, layers.data()), "vkEnumerateInstanceLayerProperties");
    return std::ranges::any_of(layers, [name](const VkLayerProperties& layer) { return layer.layerName == name; });
}

VkInstance CreateInstance(const bool hasValidation) {
    constexpr VkApplicationInfo application{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Vishengine Vulkan sandbox",
        .applicationVersion = VK_MAKE_API_VERSION(0, 0, 1, 0),
        .pEngineName = "Vishengine",
        .engineVersion = VK_MAKE_API_VERSION(0, 0, 1, 0),
        .apiVersion = VK_API_VERSION_1_3,
    };

    // The extensions that the window system needs to show images in a window: GLFW knows which.
    uint32_t windowExtensionCount{};
    const char* const* const windowExtensions{glfwGetRequiredInstanceExtensions(&windowExtensionCount)};
    const std::span windowExtensionNames{windowExtensions, windowExtensionCount};
    std::vector<const char*> extensions(windowExtensionNames.begin(), windowExtensionNames.end());
    if (hasValidation) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        extensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
    }

    // Chained to the instance, the messenger also reports the problems of vkCreateInstance and vkDestroyInstance.
    const VkDebugUtilsMessengerCreateInfoEXT messengerInfo{MessengerInfo()};
    // Synchronization validation: finds the barriers that are missing, which the layer does not look for by default.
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

VkSurfaceKHR CreateSurface(const VkInstance instance, GLFWwindow* const window) {
    VkSurfaceKHR surface{};
    Check(glfwCreateWindowSurface(instance, window, nullptr, &surface), "glfwCreateWindowSurface");
    return surface;
}

#pragma region The GPU

std::vector<VkQueueFamilyProperties> GetQueueFamilies(const VkPhysicalDevice device) {
    uint32_t count{};
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());
    return families;
}

// A family whose queues take graphics and compute commands, and can present to the surface.
std::optional<uint32_t> FindQueueFamily(const VkPhysicalDevice device, const VkSurfaceKHR surface) {
    constexpr VkQueueFlags required{VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT};
    const std::vector<VkQueueFamilyProperties> families{GetQueueFamilies(device)};
    for (uint32_t index{0}; index < families.size(); ++index) {
        VkBool32 canPresent{VK_FALSE};
        Check(vkGetPhysicalDeviceSurfaceSupportKHR(device, index, surface, &canPresent), "vkGetPhysicalDeviceSurfaceSupportKHR");
        if ((families[index].queueFlags & required) == required && canPresent == VK_TRUE) {
            return index;
        }
    }
    return std::nullopt;
}

bool HasDeviceExtensions(const VkPhysicalDevice device) {
    uint32_t count{};
    Check(vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr), "vkEnumerateDeviceExtensionProperties");
    std::vector<VkExtensionProperties> available(count);
    Check(vkEnumerateDeviceExtensionProperties(device, nullptr, &count, available.data()), "vkEnumerateDeviceExtensionProperties");
    return std::ranges::all_of(DeviceExtensions, [&available](const std::string_view name) {
        return std::ranges::any_of(available, [name](const VkExtensionProperties& extension) { return extension.extensionName == name; });
    });
}

// Dynamic rendering (no render pass objects) and synchronization2 (the barriers of Vulkan 1.3): what the sandbox asks the device for.
bool HasFeatures(const VkPhysicalDevice device) {
    VkPhysicalDeviceVulkan13Features features13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceFeatures2 features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &features13};
    vkGetPhysicalDeviceFeatures2(device, &features);
    return features13.dynamicRendering == VK_TRUE && features13.synchronization2 == VK_TRUE;
}

void PrintQueueFamilies(const VkPhysicalDevice device) {
    const std::vector<VkQueueFamilyProperties> families{GetQueueFamilies(device)};
    for (uint32_t index{0}; index < families.size(); ++index) {
        const VkQueueFlags flags{families[index].queueFlags};
        Log::Info("      family {}: {} queue(s){}{}{}{}", index, families[index].queueCount, (flags & VK_QUEUE_GRAPHICS_BIT) ? ", graphics" : "",
                  (flags & VK_QUEUE_COMPUTE_BIT) ? ", compute" : "", (flags & VK_QUEUE_TRANSFER_BIT) ? ", transfer" : "",
                  (flags & VK_QUEUE_SPARSE_BINDING_BIT) ? ", sparse binding" : "");
    }
}

// The first discrete GPU that can do what the sandbox needs, else the first other that can.
ChosenDevice ChoosePhysicalDevice(const VkInstance instance, const VkSurfaceKHR surface) {
    uint32_t count{};
    Check(vkEnumeratePhysicalDevices(instance, &count, nullptr), "vkEnumeratePhysicalDevices");
    std::vector<VkPhysicalDevice> devices(count);
    Check(vkEnumeratePhysicalDevices(instance, &count, devices.data()), "vkEnumeratePhysicalDevices");

    std::optional<ChosenDevice> chosen;
    bool isChosenDiscrete{false};
    for (const VkPhysicalDevice device : devices) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(device, &properties);
        const std::optional<uint32_t> queueFamily{FindQueueFamily(device, surface)};
        const bool isSuitable{properties.apiVersion >= VK_API_VERSION_1_3 && queueFamily && HasDeviceExtensions(device) && HasFeatures(device)};
        const bool isDiscrete{properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU};

        Log::Info("  {}, Vulkan {}.{}.{}, {}", properties.deviceName, VK_API_VERSION_MAJOR(properties.apiVersion),
                  VK_API_VERSION_MINOR(properties.apiVersion), VK_API_VERSION_PATCH(properties.apiVersion),
                  isSuitable ? "can run the sandbox" : "cannot run the sandbox");
        PrintQueueFamilies(device);

        if (isSuitable && (!chosen || (isDiscrete && !isChosenDiscrete))) {
            chosen = ChosenDevice{device, *queueFamily};
            isChosenDiscrete = isDiscrete;
        }
    }
    if (!chosen) {
        throw std::runtime_error("No GPU has Vulkan 1.3, a queue for graphics, compute and presenting, VK_KHR_swapchain, dynamic rendering and synchronization2");
    }
    return *chosen;
}

#pragma endregion

VkDevice CreateDevice(const VkPhysicalDevice physicalDevice, const uint32_t queueFamily) {
    constexpr float priority{1.0f};
    const VkDeviceQueueCreateInfo queueInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = queueFamily,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };

    // A feature is off until the device is asked for it, also one that the GPU has.
    constexpr VkPhysicalDeviceVulkan13Features features13{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .synchronization2 = VK_TRUE,
        .dynamicRendering = VK_TRUE,
    };
    const VkDeviceCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features13,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queueInfo,
        .enabledExtensionCount = static_cast<uint32_t>(DeviceExtensions.size()),
        .ppEnabledExtensionNames = DeviceExtensions.data(),
    };

    VkDevice device{};
    Check(vkCreateDevice(physicalDevice, &info, nullptr, &device), "vkCreateDevice");
    return device;
}

}

Context::Context(GLFWwindow* const window) {
    uint32_t loaderVersion{};
    Check(vkEnumerateInstanceVersion(&loaderVersion), "vkEnumerateInstanceVersion");
    Log::Info("Vulkan loader {}.{}.{}", VK_API_VERSION_MAJOR(loaderVersion), VK_API_VERSION_MINOR(loaderVersion), VK_API_VERSION_PATCH(loaderVersion));

    const bool hasValidation{HasLayer(ValidationLayer)};
    if (!hasValidation) {
        Log::Warning("{} not found: nothing checks the Vulkan calls", ValidationLayer);
    }
    _instance = CreateInstance(hasValidation);
    if (hasValidation) {
        _debugMessenger = CreateMessenger(_instance);
    }
    _surface = CreateSurface(_instance, window);

    Log::Info("GPUs:");
    const ChosenDevice chosen{ChoosePhysicalDevice(_instance, _surface)};
    _physicalDevice = chosen.device;
    _queueFamily = chosen.queueFamily;
    _device = CreateDevice(_physicalDevice, _queueFamily);
    vkGetDeviceQueue(_device, _queueFamily, 0, &_queue);

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(_physicalDevice, &properties);
    Log::Info("Using {}, queue family {}", properties.deviceName, _queueFamily);
}

Context::~Context() {
    // Reverse order of creation. A constructor that threw leaves the rest to the end of the program.
    vkDestroyDevice(_device, nullptr);
    vkDestroySurfaceKHR(_instance, _surface, nullptr);
    if (_debugMessenger != VK_NULL_HANDLE) {
        DestroyMessenger(_instance, _debugMessenger);
    }
    vkDestroyInstance(_instance, nullptr);
}

#pragma region Getters

VkPhysicalDevice Context::GetPhysicalDevice() const {
    return _physicalDevice;
}

VkSurfaceKHR Context::GetSurface() const {
    return _surface;
}

VkDevice Context::GetDevice() const {
    return _device;
}

uint32_t Context::GetQueueFamily() const {
    return _queueFamily;
}

VkQueue Context::GetQueue() const {
    return _queue;
}

#pragma endregion
