#include "Context.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <cstdlib>
#include <exception>
#include <print>
#include <stdexcept>
#include <string_view>

namespace {

// The loader looks for the validation layer in the places the SDK registered. An SDK that is only unpacked (build/toolchain) did not
// register anything: this tells the loader where the layer is. Windows only.
void AddLayerPath() {
    const std::string_view layerDirectory{VULKAN_LAYER_DIRECTORY};
    if (!layerDirectory.empty() && std::getenv("VK_ADD_LAYER_PATH") == nullptr) {
        _putenv_s("VK_ADD_LAYER_PATH", layerDirectory.data());
    }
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

    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        glfwWaitEvents();
    }
}

}

int main() {
    int exitCode{0};
    try {
        Run();
    } catch (const std::exception& exception) {
        std::println(stderr, "{}", exception.what());
        exitCode = 1;
    }
    // Also destroys the window, after the Context that holds its surface.
    glfwTerminate();
    return exitCode;
}
