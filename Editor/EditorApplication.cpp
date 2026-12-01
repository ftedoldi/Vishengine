#include "EditorApplication.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Core/Log.h"
#include "Core/RenderTargetFactory.h"
#include "Editor/EditorCameraFactory.h"
#include "Editor/Resources/DebugDrawSettings.h"
#include "Editor/Resources/EditorCameraCapture.h"
#include "Editor/Resources/PendingSelection.h"
#include "Editor/Resources/PickingRayLine.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Editor/Systems/EditorCameraMoveSystem.h"
#include "Editor/Systems/PickRequestSystem.h"
#include "Editor/Systems/PickSelectionSystem.h"
#include "Platform/Paths.h"
#include "ScopedTimer.h"

EditorApplication::EditorApplication(const std::filesystem::path& modelPath) {
    auto& registry{_engine.GetRegistry()};
    registry.ctx().emplace<EditorCameraCapture>();
    registry.ctx().emplace<ScenePanelInputState>();
    registry.ctx().emplace<DebugDrawSettings>();
    registry.ctx().emplace<PendingSelection>();
    registry.ctx().emplace<PickingRayLine>();

    const auto& window{_engine.GetWindow()};
    const auto aspectRatio{static_cast<float>(window.GetWidth()) / static_cast<float>(window.GetHeight())};
    const auto camera{EditorCameraFactory::CreateEditorCamera(registry, glm::vec3{0.f}, 45.f, aspectRatio, 0.1f, 300.f, CameraType::Perspective)};
    registry.emplace<ActiveCameraTag>(camera);
    RenderTargetFactory::CreateView(registry, camera, _engine.GetMainFramebuffer(), {RenderLayer::DebugLines});
    const EditorViewports viewports{.Scene = _engine.GetMainFramebuffer(), .CullingDebug = _engine.AddViewportFramebuffer()};

    _engine.LoadScene(modelPath);

    _engine.GetDispatcher().sink<EditorEvents::ImportModelRequestedEvent>().connect<&EditorApplication::_onImportModelRequested>(this);
    _guiDrawer = std::make_unique<GUIDrawer>(window.GetGLFWWindow(), &_engine.GetFramebuffers(), viewports, Paths::GetAssetsDirectory());
}

void EditorApplication::Update() {
    _engine.Run([this] { _tick(); });
}

void EditorApplication::_tick() {
    auto& registry{_engine.GetRegistry()};

    // ---- Sync point.
    _engine.BeginFrame();

    // ---- Input.
    // Before everything that writes ViewTransform and Projection: the user clicked on what the last frame drew.
    { PROFILE_SCOPE("Pick Request"); PickRequestSystem::Update(registry); }
    // writes: FlySpeed, RelativeTransform, TransformDirtyFlag
    { PROFILE_SCOPE("EditorCam");    EditorCameraMoveSystem::Update(registry); }

    // ---- Simulation and rendering.
    // After EditorCam: TransformDirtyFlag.
    _engine.Simulate();
    { PROFILE_SCOPE("GUI Begin"); _guiDrawer->BeginFrame(); }
    // After Simulate, and after Pick Request: PickRequest. writes: PickResult
    _engine.Render();
    // After Render: PickResult. writes: SelectedTag
    { PROFILE_SCOPE("Picking"); PickSelectionSystem::Update(registry); }

    // ---- User interface.
    // After Render: it displays the framebuffers. It may edit any component; entities are only marked with DeadTag.
    { PROFILE_SCOPE("GUI Draw");   _guiDrawer->DrawUI(registry, _engine.GetDispatcher()); }
    { PROFILE_SCOPE("GUI Render"); _guiDrawer->Render(); }

    // ---- Cleanup.
    // After GUI Draw: DeadTag.
    _engine.EndFrame();
}

void EditorApplication::_onImportModelRequested(const EditorEvents::ImportModelRequestedEvent& importModelRequestedEvent) {
    if (_engine.ImportModel(importModelRequestedEvent.ModelPath)) {
        Log::Info("Added {} to the scene", Paths::ToUtf8(importModelRequestedEvent.ModelPath.filename()));
    }
}
