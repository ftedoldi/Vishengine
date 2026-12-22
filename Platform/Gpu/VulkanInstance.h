#pragma once

#include "Platform/Gpu/VulkanHandles.h"

#include <cstdint>

/// @brief Whether a device can show images in a window. For Window, GLFW must be initialized.
enum class GpuPresentation : uint8_t {
    None,
    Window,
};

/// @brief The driver as the program uses it, and the messages of its validation layer, which go to the log.
class VulkanInstance {
public:
    /// @brief Throws when the driver does not do.
    /// @note The layer is used in a debug build unless VISHENGINE_VULKAN_VALIDATION is 0, and in a release one only when it is 1.
    explicit VulkanInstance(GpuPresentation presentation);

#pragma region Getters

    [[nodiscard]] VkInstance GetHandle() const;

    [[nodiscard]] bool HasValidation() const;

#pragma endregion

private:
    VE::Vulkan::Unique<VkInstance, VE::Vulkan::RootDeleter> _instance;

    // None without the validation layer.
    VE::Vulkan::Unique<VkDebugUtilsMessengerEXT, VE::Vulkan::InstanceDeleter> _messenger{};
};
