#pragma once

#include "Engine.h"

#include <filesystem>

/**
 * \brief Shows a scene, without the editor.
 */
class Game {
public:
    /**
     * \brief Opens the window and loads the scene.
     * \param modelPath The file of the model to show, empty for the default scene.
     */
    explicit Game(const std::filesystem::path& modelPath = {});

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
