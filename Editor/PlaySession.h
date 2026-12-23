#pragma once

#include "Core/App/Engine.h"
#include "Core/App/GameLogic.h"

#include <entt/entt.hpp>

#include <vector>

/**
 * \brief Runs a game in the editor. The game starts with the simulation, and is paused with it. While it is played, the
 *  scene as it was before is in the resource SceneBeforePlay.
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
     * \brief Ends the game and puts the scene back as it was before, with the same entity selected. It does nothing while
     *  the scene is edited. Only between two frames, or when an event is delivered.
     */
    void Stop();

    /**
     * \brief Ends the game and pauses the simulation, because another scene took the place of the one that was played.
     */
    void End();

private:
    // False when the scene cannot be copied: it is not played then, because there would be no way back.
    bool _start();

    Engine& _engine;

    GameStart _startGame;

    // Empty when there is no game, also while the scene is played.
    GameLogic _logic{};

    // The entities that are in the copy of the scene, in its order.
    std::vector<entt::entity> _copiedEntities{};
};
