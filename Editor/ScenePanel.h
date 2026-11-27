#pragma once

#include "Controllers/FramebuffersController.h"
#include "EditorState.h"
#include "IPanel.h"

#include "imgui.h"

#include <entt/entt.hpp>

/**
 * @brief The 3D viewport: shows the main framebuffer, the transform gizmo of the selection and a small stats overlay.
 *
 * The main framebuffer is kept at the panel's size in pixels, so the image is never stretched.
 */
class ScenePanel final : public IPanel {
public:
    ScenePanel(const FramebuffersController* framebuffersController, EditorState& editorState);

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    void _notifyViewportChanges(ImVec2 contentPosition, ImVec2 contentSize, entt::dispatcher& dispatcher);

    void _handleShortcuts(entt::dispatcher& dispatcher, entt::registry& registry);

    void _drawGizmo(ImVec2 position, ImVec2 size, entt::registry& registry) const;

    void _drawOverlay(ImVec2 position, entt::registry& registry) const;

    const FramebuffersController* _framebuffersController{};

    EditorState& _editorState;

    ImVec2 _lastSize{};

    ImVec2 _lastPosition{};

    ImVec2 _lastFramebufferSize{};
};
