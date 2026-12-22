#pragma once

#include "AssetStores/Handle.h"
#include "Editor/ImageTextures.h"
#include "RenderingComponents/FramebufferStore.h"
#include "Editor/EditorState.h"
#include "IPanel.h"
#include "Platform/Gpu/Framebuffer.h"

#include "imgui.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>

/**
 * \brief Shows the scene, the gizmo of the selected entity and some numbers about the view. The image is as large as
 *  the panel, in pixels: it is never stretched.
 */
class ScenePanel final : public IPanel {
public:
    /**
     * \brief Makes the panel.
     * \param framebuffers The framebuffers of the engine. They outlive the panel.
     * \param textures Gives the images to ImGui. It outlives the panel.
     * \param viewport The framebuffer to show, which is kept as large as the panel.
     * \param editorState The settings of the gizmo, which the panel uses and changes. They outlive the panel.
     */
    ScenePanel(const FramebufferStore* framebuffers, ImageTextures* textures, Handle<Framebuffer> viewport, EditorState& editorState);

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    void _updateViewportSize(ImVec2 contentSize, entt::registry& registry);

    void _handleShortcuts(entt::registry& registry);

    // Whether the gizmo is under the cursor or being dragged.
    [[nodiscard]] bool _drawGizmo(ImVec2 position, ImVec2 size, entt::registry& registry) const;

    void _drawOverlay(ImVec2 position, const entt::registry& registry) const;

    const FramebufferStore* _framebuffers{};

    ImageTextures* _textures{};

    Handle<Framebuffer> _viewport{};

    EditorState& _editorState;

    glm::ivec2 _framebufferSize{};
};
