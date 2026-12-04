#pragma once

#include "RenderingComponents/FramebufferStore.h"
#include "Editor/EditorLayer.h"

#include "GLFW/glfw3.h"
#include <entt/entt.hpp>

#include <filesystem>
#include <string>

// Owns the ImGui context and drives the EditorLayer each frame.
//
// Correct per-frame call order (see EditorApplication):
//   1. BeginFrame(): clear the screen, call ImGui::NewFrame()
//   2. Engine::Render(): render the scene into the offscreen framebuffer
//   3. DrawUI(): build all the editor panels (they read the framebuffer texture)
//   4. Render(): ImGui::Render() + RenderDrawData
class GUIDrawer {
public:
    GUIDrawer(GLFWwindow* window,
              const FramebufferStore* framebuffers,
              const EditorViewports& viewports,
              const std::filesystem::path& assetsRoot);

    ~GUIDrawer();

    GUIDrawer(const GUIDrawer&) = delete;

    GUIDrawer& operator=(const GUIDrawer&) = delete;

    GUIDrawer(GUIDrawer&&) = delete;

    GUIDrawer& operator=(GUIDrawer&&) = delete;

#pragma region Frame

    // Step 1: clear the default framebuffer and start a new ImGui frame.
    void BeginFrame();

    // Step 3: build all ImGui panel draw-lists (call AFTER the renderer).
    void DrawUI(entt::registry& registry, entt::dispatcher& dispatcher);

    // Step 4: submit ImGui draw-lists to OpenGL.
    void Render();

#pragma endregion

private:
    EditorLayer _editorLayer;

    // ImGui keeps a pointer to the layout file path: it must outlive the context.
    std::string _layoutFilePath{};
};
