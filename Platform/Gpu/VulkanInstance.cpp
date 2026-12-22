#include "VulkanInstance.h"

#include "Core/Log.h"
#include "Platform/Environment.h"
#include "Platform/Gpu/VulkanCalls.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using VE::Vulkan::Check;
using VE::Vulkan::InstanceDeleter;
using VE::Vulkan::Unique;

constexpr const char* ValidationLayer{"VK_LAYER_KHRONOS_validation"};

// The build type is only known as a macro: a debug build is one that keeps its asserts.
#if defined(NDEBUG)
constexpr bool IsDebugBuild{false};
#else
constexpr bool IsDebugBuild{true};
#endif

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
    const auto layers{VE::Vulkan::Enumerate<VkLayerProperties>("vkEnumerateInstanceLayerProperties", vkEnumerateInstanceLayerProperties)};
    return std::ranges::any_of(layers, [name](const VkLayerProperties& layer) { return layer.layerName == name; });
}

// The layer slows the CPU a lot, and who runs a release build is not who checks it.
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

// What the window system needs to show images in a window, which GLFW knows, and what the validation layer needs.
std::vector<const char*> ExtensionsFor(const GpuPresentation presentation, const bool hasValidation) {
    std::vector<const char*> extensions{};
    if (presentation == GpuPresentation::Window) {
        uint32_t count{};
        const char* const* const windowExtensions{glfwGetRequiredInstanceExtensions(&count)};
        if (windowExtensions == nullptr) {
            throw std::runtime_error("GLFW cannot find the Vulkan loader (vulkan-1.dll)");
        }
        extensions.assign(windowExtensions, windowExtensions + count);
    }
    if (hasValidation) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        extensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
    }
    return extensions;
}

Unique<VkInstance, VE::Vulkan::RootDeleter> MakeInstance(const GpuPresentation presentation, const bool hasValidation) {
    constexpr VkApplicationInfo application{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Vishengine",
        .applicationVersion = VK_MAKE_API_VERSION(0, 0, 1, 0),
        .pEngineName = "Vishengine",
        .engineVersion = VK_MAKE_API_VERSION(0, 0, 1, 0),
        .apiVersion = VK_API_VERSION_1_3,
    };
    const std::vector<const char*> extensions{ExtensionsFor(presentation, hasValidation)};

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
    return Unique<VkInstance, VE::Vulkan::RootDeleter>{instance};
}

Unique<VkDebugUtilsMessengerEXT, InstanceDeleter> MakeMessenger(const VkInstance instance) {
    // The function of an extension is not in the loader: it is asked for by name.
    const auto create{reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"))};
    const VkDebugUtilsMessengerCreateInfoEXT info{MessengerInfo()};
    VkDebugUtilsMessengerEXT messenger{};
    Check(create(instance, &info, nullptr, &messenger), "vkCreateDebugUtilsMessengerEXT");
    return Unique<VkDebugUtilsMessengerEXT, InstanceDeleter>{messenger, {instance}};
}

}

VulkanInstance::VulkanInstance(const GpuPresentation presentation) {
    const bool hasValidation{UseValidation()};
    _instance = MakeInstance(presentation, hasValidation);
    if (hasValidation) {
        _messenger = MakeMessenger(_instance.get());
    }
}

#pragma region Getters

VkInstance VulkanInstance::GetHandle() const {
    return _instance.get();
}

bool VulkanInstance::HasValidation() const {
    return _messenger != nullptr;
}

#pragma endregion
