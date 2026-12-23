#include "PlaySession.h"

#include "Core/Log.h"
#include "Core/Serialization/SceneWriter.h"
#include "Editor/EditorSelection.h"
#include "Editor/Resources/SceneBeforePlay.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/SimulationSettings.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstddef>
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
    if (!scenePanel.HasKeyboard) {
        input.Keys.reset();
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
    if (!registry.ctx().get<const SceneBeforePlay>().Copy && !_start()) {
        return;
    }
    if (_logic) {
        NarrowInputToViewport(registry);
        _logic(registry);
    }
}

void PlaySession::Stop() {
    auto& registry{_engine.GetRegistry()};
    auto copy{std::move(registry.ctx().get<SceneBeforePlay>().Copy)};
    if (!copy) {
        return;
    }
    const auto selected{std::ranges::find(_copiedEntities, EditorSelection::GetSelected(registry))};
    const auto selectedIndex{static_cast<std::size_t>(selected - _copiedEntities.begin())};
    // Before the scene that it is played in goes.
    End();
    const auto entities{_engine.RestoreScene(std::move(*copy))};
    // Out of the list when nothing was selected, or something that the game made.
    if (selectedIndex < entities.size()) {
        EditorSelection::Select(registry, entities[selectedIndex]);
    }
}

void PlaySession::End() {
    _logic = {};
    _copiedEntities.clear();
    auto& context{_engine.GetRegistry().ctx()};
    context.get<SceneBeforePlay>().Copy.reset();
    auto& simulation{context.get<SimulationSettings>()};
    simulation.IsPaused = true;
    simulation.PendingSteps = 0;
}

bool PlaySession::_start() {
    auto& registry{_engine.GetRegistry()};
    auto copy{VE::Serialization::WriteScene(registry)};
    if (!copy) {
        Log::Error("The scene is not played, because it could not be copied: {}", copy.error());
        registry.ctx().get<SimulationSettings>().IsPaused = true;
        return false;
    }
    registry.ctx().get<SceneBeforePlay>().Copy = std::move(*copy);
    _copiedEntities = VE::Serialization::CollectSceneEntities(registry);
    if (_startGame) {
        _logic = _startGame(_engine);
    }
    return true;
}
