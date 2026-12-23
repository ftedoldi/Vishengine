#include "Game.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/NotSavedTag.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Resources/ViewportSizes.h"
#include "ScopedTimer.h"

#include <cassert>

namespace {

entt::entity FindOrMakeCamera(entt::registry& registry) {
    // The first that was added: a view goes from the last.
    if (const auto sceneCameras{registry.view<const Camera>()}; !sceneCameras.empty()) {
        return sceneCameras.back();
    }
    const auto camera{CameraFactory::CreateGameCamera(registry, glm::vec3{0.f}, Camera{}, 1.f)};
    registry.emplace<NotSavedTag>(camera);
    return camera;
}

}

Game::Game(const std::filesystem::path& scenePath, GameStart startGame) {
    _engine.LoadScene(scenePath);

    auto& registry{_engine.GetRegistry()};
    const auto camera{FindOrMakeCamera(registry)};
    registry.emplace<ActiveCameraTag>(camera);
    RenderTargetFactory::CreateView(registry, camera, _engine.GetMainFramebuffer());

    if (startGame) {
        _logic = startGame(_engine);
    }
}

void Game::Run() {
    _engine.Run([this] { _tick(); });
}

Engine& Game::GetEngine() {
    return _engine;
}

void Game::_tick() {
    _engine.BeginFrame();

    // The view fills the window.
    const auto& window{_engine.GetWindow()};
    auto& registry{_engine.GetRegistry()};
    registry.ctx().get<ViewportSizes>().Sizes[_engine.GetMainFramebuffer()] = {window.GetWidth(), window.GetHeight()};

    // After BeginFrame: the input, the time. Also while the simulation is paused: the game may be what paused it.
    if (_logic) {
        PROFILE_SCOPE("Game");
        _logic(registry);
    }
    // After Game: what it moved.
    _engine.Simulate();
    // After Simulate: transforms, projections.
    _engine.Render();
    // After Render: the main framebuffer.
    // Not null: nothing removes the main framebuffer.
    const auto* const mainFramebuffer{_engine.GetFramebuffers().Get(_engine.GetMainFramebuffer())};
    assert(mainFramebuffer);
    // None while the window has no size.
    if (const auto* const windowImage{_engine.GetSwapchain().GetImage()}) {
        mainFramebuffer->PresentToWindow(*windowImage);
    }

    _engine.EndFrame();
}
