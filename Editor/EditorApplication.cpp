#include "EditorApplication.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Components/RenderingComponents.h"
#include "Core/Log.h"
#include "Core/Reflection/RegistryBindings.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Core/Serialization/SceneFile.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Editor/EditorCameraFactory.h"
#include "Editor/EditorViewports.h"
#include "Editor/Resources/OpenScene.h"
#include "Editor/Resources/PendingSelection.h"
#include "Editor/Resources/SceneBeforePlay.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Editor/Resources/ViewportClick.h"
#include "Editor/Systems/Debug/PickingRaySystem.h"
#include "Editor/Systems/PickRequestSystem.h"
#include "Editor/Systems/PickSelectionSystem.h"
#include "Platform/Paths.h"
#include "Resources/DisplaySettings.h"
#include "Resources/SimulationSettings.h"
#include "ScopedTimer.h"

#include <utility>

EditorApplication::EditorApplication(const std::filesystem::path& scenePath, GameStart startGame) : _playSession{_engine, std::move(startGame)} {
    auto& registry{_engine.GetRegistry()};
    registry.ctx().emplace<ScenePanelInputState>();
    registry.ctx().emplace<PendingSelection>();
    registry.ctx().emplace<ViewportClick>();
    registry.ctx().emplace<OpenScene>();
    registry.ctx().emplace<SceneBeforePlay>();

    const auto& window{_engine.GetWindow()};
    const auto aspectRatio{static_cast<float>(window.GetWidth()) / static_cast<float>(window.GetHeight())};
    const auto camera{EditorCameraFactory::CreateEditorCamera(registry, glm::vec3{0.f}, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, aspectRatio)};
    registry.emplace<ActiveCameraTag>(camera);
    RenderTargetFactory::CreateView(registry, camera, _engine.GetMainFramebuffer(), {RenderLayer::DebugLines});
    const EditorViewports viewports{.Scene = _engine.GetMainFramebuffer(), .CullingDebug = _engine.AddViewportFramebuffer()};

    // Not the file when the default scene took its place: saving would write that one over it.
    if (_engine.LoadScene(scenePath) && VE::Serialization::IsSceneFile(scenePath)) {
        registry.ctx().get<OpenScene>().Path = scenePath;
    }
    // The scene is edited first: the simulation starts with Play.
    registry.ctx().get<SimulationSettings>().IsPaused = true;
    // The ropes and the loose particles are only drawn with debug lines, for now.
    registry.ctx().get<DebugShowFlags>().PhysicsLines = true;
    // The times of the profiler are the real ones: with it, who waits for the GPU first also waits for the display. It can be put
    // back from the profiler.
    registry.ctx().get<DisplaySettings>().VSync = false;
    // Only the editor queries the octree: to pick the lights, which have no mesh.
    RegistryBindings::ConnectOctree(registry);
    SpatialSystem::Init(registry);

    _engine.GetDispatcher().sink<EditorEvents::ImportModelRequestedEvent>().connect<&EditorApplication::_onImportModelRequested>(this);
    _engine.GetDispatcher().sink<EditorEvents::OpenSceneRequestedEvent>().connect<&EditorApplication::_onOpenSceneRequested>(this);
    _engine.GetDispatcher().sink<EditorEvents::SaveSceneRequestedEvent>().connect<&EditorApplication::_onSaveSceneRequested>(this);
    _engine.GetDispatcher().sink<EditorEvents::StopRequestedEvent>().connect<&EditorApplication::_onStopRequested>(this);
    _guiDrawer = std::make_unique<GUIDrawer>(_engine.GetDevice(), _engine.GetSwapchain(), window.GetGLFWWindow(), &_engine.GetFramebuffers(), viewports,
                                             Paths::GetAssetsDirectory());
}

void EditorApplication::Run() {
    _engine.Run([this] { _tick(); });
}

Engine& EditorApplication::GetEngine() {
    return _engine;
}

void EditorApplication::_tick() {
    auto& registry{_engine.GetRegistry()};

    // ---- Sync point.
    _engine.BeginFrame();

    // ---- Input.
    // Before everything that writes ViewTransform and Projection: the user clicked on what the last frame drew.
    { PROFILE_SCOPE("Pick Request"); PickRequestSystem::Update(registry); }
    // After Pick Request: ViewportClick. writes: DebugLines
    { PROFILE_SCOPE("Picking ray");  PickingRaySystem::Update(registry); }
    // writes: FlySpeed, RelativeTransform, TransformDirtyFlag
    { PROFILE_SCOPE("EditorCam");    _editorCameraMoveSystem.Update(registry); }

    // ---- The game.
    // After Pick Request and EditorCam: they read the input, of which the game gets only its part.
    { PROFILE_SCOPE("Game"); _playSession.Update(); }

    // ---- Simulation and rendering.
    // After EditorCam: TransformDirtyFlag. After Game: what it moved.
    _engine.Simulate();
    // After Simulate: TransformChanges, WorldTransform. writes: OctreeLocation, Octree
    { PROFILE_SCOPE("Spatial"); _spatialSystem.Update(registry); }
    { PROFILE_SCOPE("GUI Begin"); _guiDrawer->BeginFrame(); }
    // After Simulate, and after Pick Request: MeshPicking, which it answers.
    _engine.Render();
    // After Render: MeshPicking. writes: SelectedTag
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

void EditorApplication::_onOpenSceneRequested(const EditorEvents::OpenSceneRequestedEvent& openSceneRequestedEvent) {
    const auto& path{openSceneRequestedEvent.ScenePath};
    if (_engine.OpenScene(path)) {
        // As at the start: it is edited first.
        _playSession.End();
        _engine.GetRegistry().ctx().get<OpenScene>().Path = path;
        Log::Info("Opened {}", Paths::ToUtf8(path.filename()));
    }
}

void EditorApplication::_onSaveSceneRequested(const EditorEvents::SaveSceneRequestedEvent& saveSceneRequestedEvent) {
    const auto& path{saveSceneRequestedEvent.ScenePath};
    if (_engine.SaveScene(path)) {
        _engine.GetRegistry().ctx().get<OpenScene>().Path = path;
        Log::Info("Saved {}", Paths::ToUtf8(path.filename()));
    }
}

void EditorApplication::_onStopRequested(EditorEvents::StopRequestedEvent) {
    _playSession.Stop();
}
