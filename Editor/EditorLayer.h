#pragma once

#include "ConsolePanel.h"
#include "ContentBrowserPanel.h"
#include "RenderingComponents/FramebufferStore.h"
#include "DebugFramebufferPanel.h"
#include "EditorState.h"
#include "EditorViewports.h"
#include "ImageTextures.h"
#include "HierarchyPanel.h"
#include "InspectorPanel.h"
#include "ProfilerPanel.h"
#include "ScenePanel.h"
#include "ToolbarPanel.h"

#include <entt/entt.hpp>
#include <filesystem>

/**
 * \brief The user interface of the editor: the main menu, the toolbar, the space where the panels are docked, and
 *  every panel.
 */
class EditorLayer {
public:
    /**
     * \brief Makes the panels.
     * \param framebuffers The framebuffers of the engine. They outlive the user interface.
     * \param textures Gives the images to ImGui. It outlives the user interface.
     * \param viewports The framebuffers that the panels show.
     * \param assetsRoot The folder of the assets, for the content browser.
     */
    EditorLayer(const FramebufferStore* framebuffers, ImageTextures* textures, const EditorViewports& viewports, const std::filesystem::path& assetsRoot);

    /**
     * \brief Lays out the user interface, inside a frame of ImGui. What the user changes in the scene is seen in the
     *  next frame.
     * \param dispatcher Gets the events of what the user asks.
     * \param registry The registry of the scene.
     */
    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry);

private:
    void _drawMenuBar(entt::dispatcher& dispatcher, entt::registry& registry);

    void _drawDockSpace(entt::registry& registry);

    void _drawControlsWindow();

    void _drawAboutPopup();

    EditorState _editorState{};

    ToolbarPanel _toolbar;
    HierarchyPanel _hierarchy{};
    InspectorPanel _inspector{};
    ScenePanel _scene;
    ConsolePanel _console{};
    ContentBrowserPanel _contentBrowser;
    DebugFramebufferPanel _debugFramebufferPanel;
    ProfilerPanel _profiler{};

    bool _showControls{false};

    bool _openAboutPopup{false};
};
