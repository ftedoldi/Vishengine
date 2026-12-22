#pragma once

#include "AssetStores/Handle.h"
#include "Editor/ImageTextures.h"
#include "RenderingComponents/FramebufferStore.h"
#include "IPanel.h"
#include "Platform/Gpu/Framebuffer.h"

#include "imgui.h"

#include <entt/entt.hpp>

/**
 * \brief Shows the scene from a camera of its own, with a box around each entity: red in the frustum of the camera of
 *  the editor, green out of it. Hidden until the user asks for it.
 */
class DebugFramebufferPanel final : public IPanel {
public:
    /**
     * \brief Makes the panel, hidden.
     * \param framebuffers The framebuffers of the engine. They outlive the panel.
     * \param textures Gives the images to ImGui. It outlives the panel.
     * \param viewport The framebuffer that the view of the panel is drawn on.
     */
    DebugFramebufferPanel(const FramebufferStore* framebuffers, ImageTextures* textures, Handle<Framebuffer> viewport);

#pragma region Frame

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

    /**
     * \brief Stops drawing the view while the panel is hidden. Called in every frame, whether the panel is visible or
     *  not.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

#pragma endregion

private:
    void _createDebugCamera(entt::registry& registry);

    const FramebufferStore* _framebuffers{};

    ImageTextures* _textures{};

    Handle<Framebuffer> _viewport{};

    entt::entity _debugViewEntity{entt::null};
};
