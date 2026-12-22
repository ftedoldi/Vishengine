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

/**
 * \brief Draws the user interface of the editor over the frame. There is one at a time.
 */
class GUIDrawer {
public:
    /**
     * \brief Makes the user interface of a window.
     * \param device The GPU device. It outlives the drawer.
     * \param swapchain The images of the window. It outlives the drawer.
     * \param window The window. It outlives the drawer.
     * \param framebuffers The images that the panels show. They outlive the drawer.
     * \param viewports Which framebuffer each panel shows.
     * \param assetsRoot The folder of the assets, for the content browser.
     */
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

    /**
     * \brief Begins a frame of the user interface and reads its input. Before DrawUI().
     */
    void BeginFrame();

    /**
     * \brief Lays out the panels, after the scene that they show was drawn.
     * \param registry The registry of the scene.
     * \param dispatcher Gets the events of what the user asks.
     */
    void DrawUI(entt::registry& registry, entt::dispatcher& dispatcher);

    /**
     * \brief Draws the panels on the image of the window. Last in a frame, after DrawUI().
     */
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
