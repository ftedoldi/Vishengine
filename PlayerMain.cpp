#include "Core/Game.h"
#include "Platform/CommandLine.h"

int main(const int argc, char** argv) {
    // An optional model path can be passed on the command line; otherwise the bundled default scene is loaded.
    Game game{CommandLine::GetModelPath(argc, argv)};
    game.Update();
    return 0;
}
