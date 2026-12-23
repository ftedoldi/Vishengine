#pragma once

#include "Core/App/Engine.h"
#include "Core/App/GameLogic.h"
#include "Editor/EditorEvents.h"
#include "Editor/GUIDrawer.h"
#include "Editor/PlaySession.h"
#include "Editor/Systems/EditorCameraMoveSystem.h"
#include "Systems/SpatialSystem.h"

#include <filesystem>
#include <memory>

/**
 * \brief The editor: an engine, the systems that only an editor needs, and the user interface.
 */
class EditorApplication {
public:
    /**
     * \brief Opens the window and loads the scene. The simulation is paused until the user starts it.
     * \param scenePath The file of the scene, or of a model to begin one with, empty for the default scene.
     * \param startGame Starts the game that the scenes are of, when the user starts the simulation. Empty for none. The
     *  components of the game are registered before: the scene may have them.
     */
    explicit EditorApplication(const std::filesystem::path& scenePath = {}, GameStart startGame = {});

    EditorApplication(const EditorApplication&) = delete;

    EditorApplication& operator=(const EditorApplication&) = delete;

    /**
     * \brief Runs the editor until the window is closed.
     */
    void Run();

    /**
     * \brief Gives the engine, for who looks at what the editor did, as the tests do.
     * \return The engine, which lives as long as the editor.
     */
    [[nodiscard]] Engine& GetEngine();

private:
    // The pipeline of the editor: the only place that knows its systems, and the order they run in.
    void _tick();

    void _onImportModelRequested(const EditorEvents::ImportModelRequestedEvent& importModelRequestedEvent);

    void _onOpenSceneRequested(const EditorEvents::OpenSceneRequestedEvent& openSceneRequestedEvent);

    void _onSaveSceneRequested(const EditorEvents::SaveSceneRequestedEvent& saveSceneRequestedEvent);

    void _onStopRequested(EditorEvents::StopRequestedEvent);

    // Declared first so it is destroyed last: the user interface needs the window and the device.
    Engine _engine{};

    EditorCameraMoveSystem _editorCameraMoveSystem{};

    // After the engine: it uses its threads.
    SpatialSystem _spatialSystem{&_engine.GetThreadPool()};

    // After the engine: the game uses it.
    PlaySession _playSession;

    std::unique_ptr<GUIDrawer> _guiDrawer{};
};
