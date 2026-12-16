#pragma once

#include "Editor/Panels/ConsolePanel.h"
#include "Editor/Panels/ContentBrowserPanel.h"
#include "RenderingComponents/FramebufferStore.h"
#include "Editor/Panels/Debug/DebugFramebufferPanel.h"
#include "EditorState.h"
#include "EditorViewports.h"
#include "Editor/Panels/HierarchyPanel.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Panels/Debug/ProfilerPanel.h"
#include "Editor/Panels/ScenePanel.h"
#include "Editor/Panels/ToolbarPanel.h"

#include <entt/entt.hpp>
#include <filesystem>

// The editor UI: main menu, toolbar, dock space and every panel.
class EditorLayer {
public:
    EditorLayer(const FramebufferStore* framebuffers, const EditorViewports& viewports, const std::filesystem::path& assetsRoot);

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
