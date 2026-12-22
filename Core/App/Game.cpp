#include "Game.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Resources/ViewportSizes.h"

#include <cassert>

Game::Game(const std::filesystem::path& modelPath) {
    auto& registry{_engine.GetRegistry()};
    const auto camera{CameraFactory::CreateGameCamera(registry, glm::vec3{0.f}, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
    registry.emplace<ActiveCameraTag>(camera);
    RenderTargetFactory::CreateView(registry, camera, _engine.GetMainFramebuffer());
    _engine.LoadScene(modelPath);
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
    _engine.GetRegistry().ctx().get<ViewportSizes>().Sizes[_engine.GetMainFramebuffer()] = {window.GetWidth(), window.GetHeight()};

    // After BeginFrame: the input.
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
