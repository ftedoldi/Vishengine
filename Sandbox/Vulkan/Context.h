#pragma once

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <cstdint>

// What Vulkan needs before anything is drawn: the instance, the surface, the GPU, the device and its queue. OpenGL has all of it
// inside the context that GLFW makes (Core/Window.cpp). See "Phase 0b" in Docs/Vulkan.md.
class Context {
public:
    // Throws if no GPU can do what the sandbox needs.
    explicit Context(GLFWwindow* window);

    ~Context();

    Context(const Context&) = delete("owns the Vulkan objects");

    Context& operator=(const Context&) = delete("owns the Vulkan objects");

    Context(Context&&) = delete("owns the Vulkan objects");

    Context& operator=(Context&&) = delete("owns the Vulkan objects");

#pragma region Getters

    [[nodiscard]] VkPhysicalDevice GetPhysicalDevice() const;

    [[nodiscard]] VkSurfaceKHR GetSurface() const;

    [[nodiscard]] VkDevice GetDevice() const;

    [[nodiscard]] uint32_t GetQueueFamily() const;

    [[nodiscard]] VkQueue GetQueue() const;

#pragma endregion

private:
    VkInstance _instance{};

    // None when the validation layer is not found.
    VkDebugUtilsMessengerEXT _debugMessenger{};

    VkSurfaceKHR _surface{};

    VkPhysicalDevice _physicalDevice{};

    uint32_t _queueFamily{};

    VkDevice _device{};

    VkQueue _queue{};
};
