#pragma once

#include "Editor/EditorLayer.h"
#include "Editor/ImageTextures.h"
#include "RenderingComponents/FramebufferStore.h"

#include "GLFW/glfw3.h"
#include <entt/entt.hpp>

#include <filesystem>
#include <string>

class GpuDevice;
class GpuSwapchain;

// Owns the ImGui context and drives the EditorLayer each frame.
//
// Correct per-frame call order (see EditorApplication):
//   1. BeginFrame(): call ImGui::NewFrame()
//   2. Engine::Render(): render the scene into the offscreen framebuffer
//   3. DrawUI(): build all the editor panels (they read the framebuffer texture)
//   4. Render(): ImGui::Render() + draw it on the image of the window
class GUIDrawer {
public:
    GUIDrawer(GpuDevice& device,
              GpuSwapchain& swapchain,
              GLFWwindow* window,
              const FramebufferStore* framebuffers,
              const EditorViewports& viewports,
              const std::filesystem::path& assetsRoot);

    ~GUIDrawer();

    GUIDrawer(const GUIDrawer&) = delete;

    GUIDrawer& operator=(const GUIDrawer&) = delete;

    GUIDrawer(GUIDrawer&&) = delete;

    GUIDrawer& operator=(GUIDrawer&&) = delete;

#pragma region Frame

    // Step 1: start a new ImGui frame.
    void BeginFrame();

    // Step 3: build all ImGui panel draw-lists (call AFTER the renderer).
    void DrawUI(entt::registry& registry, entt::dispatcher& dispatcher);

    // Step 4: draw the ImGui draw-lists on the image of the window, over a cleared background.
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
