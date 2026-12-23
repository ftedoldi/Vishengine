#pragma once

#include "Engine.h"

#include <filesystem>

/**
 * \brief Shows a scene, without the editor.
 */
class Game {
public:
    /**
     * \brief Opens the window and loads the scene, which is seen from its camera. One without a camera is seen from the
     *  origin.
     * \param scenePath The file of the scene, or of a model to show, empty for the default scene.
     */
    explicit Game(const std::filesystem::path& scenePath = {});

    /**
     * \brief Runs the game until the window is closed.
     */
    void Run();

    /**
     * \brief Gives the engine, for who looks at what the game did, as the tests do.
     * \return The engine, which lives as long as the game.
     */
    [[nodiscard]] Engine& GetEngine();

private:
    // The pipeline of the game.
    void _tick();

    Engine _engine{};
};
