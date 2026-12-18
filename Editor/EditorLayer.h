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

// The editor UI: main menu, toolbar, dock space and every panel.
class EditorLayer {
public:
    EditorLayer(const FramebufferStore* framebuffers, ImageTextures* textures, const EditorViewports& viewports, const std::filesystem::path& assetsRoot);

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
