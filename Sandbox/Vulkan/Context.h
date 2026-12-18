#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>

struct GLFWwindow;

// What Vulkan needs before anything is drawn: the link with the driver (instance), the window's surface, the GPU chosen, the
// connection to it (device) and the queue where its commands are sent. OpenGL does all of this inside the context that GLFW makes
// (Core/Window.cpp). See "Phase 0b" in Docs/Vulkan.md.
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

#pragma endregion

private:
    void _destroy();

    VkInstance _instance{};

    // None when the validation layer is not found.
    VkDebugUtilsMessengerEXT _debugMessenger{};

    VkSurfaceKHR _surface{};

    VkPhysicalDevice _physicalDevice{};

    uint32_t _queueFamily{};

    VkDevice _device{};

    VkQueue _queue{};
};
