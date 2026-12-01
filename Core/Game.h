#pragma once

#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Controllers/ShadersController.h"
#include "Controllers/FramebuffersController.h"
#include "DataStructures/Octree.h"
#include "GUIDrawer.h"
#include "InputManager.h"
#include "ThreadPool.h"
#include "Systems/CameraProjectionUpdaterSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/EditorCameraMoveSystem.h"
#include "Systems/PickingSystem.h"
#include "Systems/RendererSystem.h"
#include "Systems/SpatialSystem.h"
#include "Systems/TransformSystem.h"
#include "Events/EditorEvents.h"
#include "Window.h"

#include <entt/entt.hpp>

#include <filesystem>
#include <memory>

class Game {
public:
    explicit Game(const std::filesystem::path& modelPath = {});

    ~Game();

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // Runs the main loop until the window is closed.
    void Update();

private:
    void _initWindow();

    void _initRenderer();

    void _initSystems();

    // Loads the model at modelPath, falling back to the bundled default scene when it is empty or fails to load.
    void _loadScene(const std::filesystem::path& modelPath);

    void _initEditor();

    void _addLight();

    // Updates the systems and draws one frame. Also called by the window while it is being resized.
    void _renderFrame();

    void _onImportModelRequested(const EditorEvents::ImportModelRequestedEvent& importModelRequestedEvent);

    // Declared first so they are destroyed last: every system below refers to the registry and the dispatcher,
    // and releases GL resources that need the window's GL context.
    entt::registry _registry{};

    entt::dispatcher _dispatcher{};

    std::unique_ptr<Window> _window{};

    // Prevents re-entrant frames (the window refresh callback can fire while events are being polled).
    bool _isRenderingFrame{false};

    ThreadPool _threadPool{};

    std::unique_ptr<MeshController> _meshController{};

    std::unique_ptr<MaterialController> _materialController{};

    std::unique_ptr<ShadersController> _shadersController{};

    std::unique_ptr<FramebuffersController> _framebuffersController{};

    std::unique_ptr<CameraProjectionUpdaterSystem> _cameraProjectionUpdaterSystem{};

    std::unique_ptr<RendererSystem> _rendererSystem{};

    std::shared_ptr<InputManager> _inputManager{};

    std::unique_ptr<EditorCameraMoveSystem> _editorCameraMoveSystem{};

    std::unique_ptr<GUIDrawer> _guiDrawer{};

    std::unique_ptr<Octree> _octree{};

    std::unique_ptr<TransformSystem> _transformSystem{};

    std::unique_ptr<SpatialSystem> _spatialSystem{};

    std::unique_ptr<PickingSystem> _pickingSystem{};

    std::unique_ptr<CameraSystem> _cameraSystem{};
};
