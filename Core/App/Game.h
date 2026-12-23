#pragma once

#include "Engine.h"
#include "GameLogic.h"

#include <filesystem>

/**
 * \brief Runs a game in a scene, without the editor. With no game it only shows the scene, and simulates it.
 */
class Game {
public:
    /**
     * \brief Opens the window and loads the scene, which is seen from its camera. One without a camera is seen from the
     *  origin.
     * \param scenePath The file of the scene, or of a model to show, empty for the default scene.
     * \param startGame Starts the game, once the scene is loaded. Empty for none. The components of the game are registered
     *  before: the scene may have them.
     */
    explicit Game(const std::filesystem::path& scenePath = {}, GameStart startGame = {});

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

    // After the engine, which it uses until it is destroyed. Empty when there is no game.
    GameLogic _logic{};
};
