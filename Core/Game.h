#pragma once

#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Controllers/ShadersController.h"
#include "Controllers/FramebuffersController.h"
#include "GUIDrawer.h"
#include "InputManager.h"
#include "ThreadPool.h"
#include "Systems/RendererSystem.h"
#include "Systems/TransformSystem.h"
#include "Events/EditorEvents.h"
#include "Events/WindowEvents.h"
#include "Window.h"

#include <entt/entt.hpp>

#include <filesystem>
#include <memory>

class Game {
public:
    explicit Game(const std::filesystem::path& modelPath = {});

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // Runs the main loop until the window is closed.
    void Update();

private:
    void _initWindow();

    void _initRenderer();

    // Creates the singletons of the scene, in the registry context, and the registry bindings.
    void _initResources();

    void _initSystems();

    // Loads the model at modelPath, falling back to the bundled default scene when it is empty or fails to load.
    void _loadScene(const std::filesystem::path& modelPath);

    void _initEditor();

    void _addLight();

    // Draws one frame, unless it cannot be drawn now. Also called by the window while it is being resized.
    void _renderFrame();

    // The pipeline: the only place that knows the systems, and the order they run in.
    void _tick();

    void _onMousePressed(const WindowsEvents::MousePressedEvent& mousePressedEvent);

    void _onImportModelRequested(const EditorEvents::ImportModelRequestedEvent& importModelRequestedEvent);

    // Declared first so they are destroyed last: everything below refers to the registry and the dispatcher,
    // and releases GL resources that need the window's GL context.
    entt::registry _registry{};

    // In the registry context, as the other resources. For what is outside of the systems: the window and the editor.
    entt::dispatcher& _dispatcher{_registry.ctx().emplace<entt::dispatcher>()};

    std::unique_ptr<Window> _window{};

    // Prevents re-entrant frames (the window refresh callback can fire while events are being polled).
    bool _isRenderingFrame{false};

    ThreadPool _threadPool{};

    std::unique_ptr<MeshController> _meshController{};

    std::unique_ptr<MaterialController> _materialController{};

    std::unique_ptr<ShadersController> _shadersController{};

    std::unique_ptr<FramebuffersController> _framebuffersController{};

    std::unique_ptr<RendererSystem> _rendererSystem{};

    std::unique_ptr<InputManager> _inputManager{};

    std::unique_ptr<GUIDrawer> _guiDrawer{};

    std::unique_ptr<TransformSystem> _transformSystem{};
};
