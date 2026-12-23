#include "PlaySession.h"

#include "Editor/Resources/ScenePanelInputState.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/SimulationSettings.h"

#include <GLFW/glfw3.h>

#include <utility>

namespace {

// Not paused, or paused with a step asked by hand.
bool IsSimulating(const entt::registry& registry) {
    const auto& context{registry.ctx()};
    return !context.get<const SimulationSettings>().IsPaused || context.get<const FrameTime>().FixedSteps > 0;
}

// Leaves to the game only what is meant for it, as if the viewport was its window.
void NarrowInputToViewport(entt::registry& registry) {
    auto& input{registry.ctx().get<InputState>()};
    const auto& scenePanel{registry.ctx().get<const ScenePanelInputState>()};
    const bool isCameraMoving{input.IsMouseButtonPressed(GLFW_MOUSE_BUTTON_RIGHT) || input.IsMouseButtonPressed(GLFW_MOUSE_BUTTON_MIDDLE)};
    if (!scenePanel.IsHovered || isCameraMoving) {
        input = {};
        return;
    }
    for (auto& mousePressed : input.MouseButtonEvents) {
        mousePressed.XMousePosition -= scenePanel.Position.x;
        mousePressed.YMousePosition -= scenePanel.Position.y;
    }
}

}

PlaySession::PlaySession(Engine& engine, GameStart startGame) : _engine{engine}, _startGame{std::move(startGame)} {}

void PlaySession::Update() {
    auto& registry{_engine.GetRegistry()};
    if (!IsSimulating(registry)) {
        return;
    }
    if (!_isPlaying) {
        _isPlaying = true;
        if (_startGame) {
            _logic = _startGame(_engine);
        }
    }
    if (_logic) {
        NarrowInputToViewport(registry);
        _logic(registry);
    }
}

void PlaySession::End() {
    _logic = {};
    _isPlaying = false;
}
