#pragma once

#include "Editor/EditorLayer.h"
#include "Editor/EditorViewports.h"
#include "Editor/ImageTextures.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSwapchain.h"
#include "RenderingComponents/FramebufferStore.h"

#include "GLFW/glfw3.h"
#include <entt/entt.hpp>

#include <filesystem>
#include <string>

/// @brief Owns the ImGui context, and draws the user interface of the editor over the frame.
class GUIDrawer {
public:
    /// @param framebuffers The images that the panels show. They outlive the drawer, as the device, the swapchain and the window.
    GUIDrawer(GpuDevice& device,
              GpuSwapchain& swapchain,
              GLFWwindow* window,
              const FramebufferStore* framebuffers,
              const EditorViewports& viewports,
              const std::filesystem::path& assetsRoot);

    ~GUIDrawer();

    GUIDrawer(const GUIDrawer&) = delete("owns the ImGui context");

    GUIDrawer& operator=(const GUIDrawer&) = delete("owns the ImGui context");

    GUIDrawer(GUIDrawer&&) = delete("ImGui keeps pointers to its members");

    GUIDrawer& operator=(GUIDrawer&&) = delete("ImGui keeps pointers to its members");

#pragma region Frame

    /// @brief First in a frame: the input of the user interface is read.
    void BeginFrame();

    /// @brief Lays out the panels, after the scene that they show was drawn.
    void DrawUI(entt::registry& registry, entt::dispatcher& dispatcher);

    /// @brief Draws the panels on the image of the window. Last in a frame, after DrawUI().
    void Render();

#pragma endregion

private:
    GpuDevice& _device;

    GpuSwapchain& _swapchain;

    // The format that the pipeline of ImGui draws in: it keeps a pointer to it.
    VkFormat _colorFormat{};

    ImageTextures _textures;

    EditorLayer _editorLayer;

    // ImGui keeps a pointer to the layout file path: it must outlive the context.
    std::string _layoutFilePath{};
};
