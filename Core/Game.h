#pragma once

#include "Engine.h"

#include <filesystem>

// Shows a scene, without the editor.
class Game {
public:
    explicit Game(const std::filesystem::path& modelPath = {});

    // Runs the main loop until the window is closed.
    void Update();

private:
    // The pipeline of the game.
    void _tick();

    Engine _engine{};
};
