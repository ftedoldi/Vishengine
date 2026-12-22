#pragma once

#include "AssetStores/Handle.h"
#include "Editor/ImageTextures.h"
#include "RenderingComponents/FramebufferStore.h"
#include "IPanel.h"
#include "Platform/Gpu/Framebuffer.h"

#include "imgui.h"

#include <entt/entt.hpp>

// Debug view: the scene seen from a separate camera, with the bounding boxes colored by the result of the editor
// camera's frustum culling (red inside, green outside).
class DebugFramebufferPanel final : public IPanel {
public:
    DebugFramebufferPanel(const FramebufferStore* framebuffers, ImageTextures* textures, Handle<Framebuffer> viewport);

#pragma region Frame

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

    // Releases the debug camera when the panel is hidden. Called every frame, whether the panel is visible or not.
    void Update(entt::registry& registry);

#pragma endregion

private:
    void _createDebugCamera(entt::registry& registry);

    const FramebufferStore* _framebuffers{};

    ImageTextures* _textures{};

    Handle<Framebuffer> _viewport{};

    entt::entity _debugViewEntity{entt::null};
};
