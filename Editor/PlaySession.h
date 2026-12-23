#pragma once

#include "Core/App/Engine.h"
#include "Core/App/GameLogic.h"

/**
 * \brief Runs a game in the editor. The game starts with the simulation, and is paused with it.
 */
class PlaySession {
public:
    /**
     * \brief Prepares to run a game, which is not started yet.
     * \param engine The engine of the editor. It outlives the session.
     * \param startGame Starts the game. Empty for none: then only the engine simulates.
     */
    PlaySession(Engine& engine, GameStart startGame);

    /**
     * \brief Runs the game for a frame, if the simulation goes on in it. After what else reads the input: the game hears
     *  it only while the cursor is over the viewport, and does not move the camera of the editor.
     */
    void Update();

    /**
     * \brief Ends the game, because another scene took the place of its own. The next one starts with the simulation.
     */
    void End();

private:
    Engine& _engine;

    GameStart _startGame;

    // Empty when there is no game, also while the scene is played.
    GameLogic _logic{};

    bool _isPlaying{false};
};
