#pragma once

#include "Controllers/FramebuffersController.h"
#include "IPanel.h"

#include "imgui.h"

#include <entt/entt.hpp>

// Debug view: the scene seen from a separate camera, with the bounding boxes colored by the result of the editor
// camera's frustum culling (red inside, green outside).
class DebugFramebufferPanel final : public IPanel {
public:
    explicit DebugFramebufferPanel(const FramebuffersController* framebuffersController);

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

    // Releases the debug camera when the panel is hidden. Called every frame, whether the panel is visible or not.
    void Update(entt::registry& registry);

private:
    void _createDebugCamera(entt::registry& registry);

    const FramebuffersController* _framebuffersController{};

    entt::entity _debugViewEntity{entt::null};

    ImVec2 _lastFramebufferSize{};
};
