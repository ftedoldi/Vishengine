#pragma once

#include "Engine.h"

#include <filesystem>

/// @brief Shows a scene, without the editor.
class Game {
public:
    /// @param modelPath See Engine::LoadScene().
    explicit Game(const std::filesystem::path& modelPath = {});

    /// @brief Runs the main loop until the window is closed.
    void Run();

    /// @brief For who looks at what the game did, as the tests do.
    [[nodiscard]] Engine& GetEngine();

private:
    // The pipeline of the game.
    void _tick();

    Engine _engine{};
};
