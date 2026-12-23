#include "Core/App/Game.h"
#include "Core/Log.h"
#include "Platform/CommandLine.h"

#include <cstdlib>
#include <exception>

int main(const int argc, char** argv) {
    // What cannot start throws (no window, no GPU that can run the engine, a shader that is missing): caught here, so that the
    // destructors run and the reason is shown.
    try {
        // The path of a scene or of a model can be passed on the command line; otherwise the bundled default scene is loaded.
        Game game{CommandLine::GetScenePath(argc, argv)};
        game.Run();
    } catch (const std::exception& exception) {
        Log::Error("{}", exception.what());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
