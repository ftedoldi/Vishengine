#pragma once

#include "Engine.h"

#include <filesystem>

// Shows a scene, without the editor.
class Game {
public:
    explicit Game(const std::filesystem::path& modelPath = {});

    // Runs the main loop until the window is closed.
    void Run();

    // For who looks at what the game did, as the tests do.
    [[nodiscard]] Engine& GetEngine();

private:
    // The pipeline of the game.
    void _tick();

    Engine _engine{};
};
