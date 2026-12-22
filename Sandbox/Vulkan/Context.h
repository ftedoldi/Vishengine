#pragma once

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <cstdint>

/**
 * \brief What Vulkan needs before anything is drawn: the instance, the surface, the GPU, the device and its queue. See
 *  Docs/Vulkan.md.
 */
class Context {
public:
    /**
     * \brief Prepares Vulkan to draw on a window. It throws when no GPU can do what the sandbox needs.
     * \param window The window to draw on. It outlives the context.
     */
    explicit Context(GLFWwindow* window);

    ~Context();

    Context(const Context&) = delete("owns the Vulkan objects");

    Context& operator=(const Context&) = delete("owns the Vulkan objects");

    Context(Context&&) = delete("owns the Vulkan objects");

    Context& operator=(Context&&) = delete("owns the Vulkan objects");

#pragma region Getters

    /**
     * \brief Gives the GPU that was chosen.
     * \return The physical device.
     */
    [[nodiscard]] VkPhysicalDevice GetPhysicalDevice() const;

    /**
     * \brief Gives the part of the window that is drawn on.
     * \return The surface. It is valid as long as the context.
     */
    [[nodiscard]] VkSurfaceKHR GetSurface() const;

    /**
     * \brief Gives the device that every object is made on.
     * \return The device. It is valid as long as the context.
     */
    [[nodiscard]] VkDevice GetDevice() const;

    /**
     * \brief Tells which family the queue is of.
     * \return The index of the queue family.
     */
    [[nodiscard]] uint32_t GetQueueFamily() const;

    /**
     * \brief Gives the queue that draws, computes and shows the images.
     * \return The queue. It is valid as long as the context.
     */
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
