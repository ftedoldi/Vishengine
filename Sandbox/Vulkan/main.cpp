#include "Context.h"
#include "Core/Log.h"
#include "Renderer.h"
#include "Swapchain.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string_view>

namespace {

// An SDK that is only unpacked (build/toolchain) registered no validation layer: this tells the loader where it is. Windows only.
void AddLayerPath() {
    constexpr std::string_view layerDirectory{VULKAN_LAYER_DIRECTORY};
    if (!layerDirectory.empty() && std::getenv("VK_ADD_LAYER_PATH") == nullptr) {
        _putenv_s("VK_ADD_LAYER_PATH", layerDirectory.data());
    }
}

// The size of the window's framebuffer in pixels: 0 while the window is minimized.
VkExtent2D FramebufferSize(GLFWwindow* const window) {
    int width{};
    int height{};
    glfwGetFramebufferSize(window, &width, &height);
    return {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
}

void Run() {
    AddLayerPath();

    if (glfwInit() == GLFW_FALSE) {
        throw std::runtime_error("Failed to initialize GLFW");
    }
    if (glfwVulkanSupported() == GLFW_FALSE) {
        throw std::runtime_error("GLFW cannot find the Vulkan loader (vulkan-1.dll)");
    }

    // No OpenGL context: the window is only a surface that Vulkan will draw on.
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow* const window{glfwCreateWindow(960, 600, "Vishengine Vulkan sandbox", nullptr, nullptr)};
    if (window == nullptr) {
        throw std::runtime_error("Failed to create the GLFW window");
    }

    const Context context{window};
    Swapchain swapchain{context, FramebufferSize(window)};
    Renderer renderer{context, swapchain};

    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        glfwPollEvents();

        // A minimized window has no framebuffer: there is nothing to draw until it is back.
        const VkExtent2D size{FramebufferSize(window)};
        if (size.width == 0 || size.height == 0) {
            glfwWaitEvents();
            continue;
        }

        // OpenGL gives the window's framebuffer its new size by itself (Core/Window.cpp:194-203 only takes note of it). A swapchain has the
        // size it was made with, and is made again when it is not the window's or when drawing says that it does not fit any more.
        const VkExtent2D current{swapchain.GetExtent()};
        if (size.width != current.width || size.height != current.height || !renderer.Draw(swapchain, static_cast<float>(glfwGetTime()))) {
            swapchain.Recreate(size);
        }
    }
}

}

int main() {
    int exitCode{EXIT_SUCCESS};
    try {
        Run();
    } catch (const std::exception& exception) {
        Log::Error("{}", exception.what());
        exitCode = EXIT_FAILURE;
    }
    // Also destroys the window, after the Context that holds its surface.
    glfwTerminate();
    return exitCode;
}
