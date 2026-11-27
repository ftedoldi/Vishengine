#include "Core/Game.h"

#include <string>

int main(const int argc, char** argv) {
    // An optional model path can be passed on the command line; otherwise the bundled default scene is loaded.
    const std::string modelPath{argc > 1 ? argv[1] : ""};

    Game game{modelPath};

    game.Update();

    return 0;
}
