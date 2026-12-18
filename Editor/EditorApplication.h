#pragma once

#include "Core/Engine.h"
#include "Editor/EditorEvents.h"
#include "Editor/GUIDrawer.h"
#include "Editor/Systems/EditorCameraMoveSystem.h"
#include "Systems/SpatialSystem.h"

#include <filesystem>
#include <memory>

// The editor: an engine, the systems that only an editor needs, and the user interface.
class EditorApplication {
public:
    explicit EditorApplication(const std::filesystem::path& modelPath = {});

    EditorApplication(const EditorApplication&) = delete;

    EditorApplication& operator=(const EditorApplication&) = delete;

    // Runs the main loop until the window is closed.
    void Run();

    // For who looks at what the editor did, as the tests do.
    [[nodiscard]] Engine& GetEngine();

private:
    // The pipeline of the editor: the only place that knows its systems, and the order they run in.
    void _tick();

    void _onImportModelRequested(const EditorEvents::ImportModelRequestedEvent& importModelRequestedEvent);

    // Declared first so it is destroyed last: the user interface needs the window and the device.
    Engine _engine{};

    EditorCameraMoveSystem _editorCameraMoveSystem{};

    // After the engine: it uses its threads.
    SpatialSystem _spatialSystem{&_engine.GetThreadPool()};

    std::unique_ptr<GUIDrawer> _guiDrawer{};
};
