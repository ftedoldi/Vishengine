#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    // Before the OpenGL headers, which define some of its macros when they are missing.
    #include <windows.h>

    #include <shellapi.h>
#endif

#include "Core/Game.h"

#include <filesystem>

namespace {

// The first command line argument, or an empty path.
std::filesystem::path GetModelPath([[maybe_unused]] const int argc, [[maybe_unused]] char** const argv) {
#if defined(_WIN32)
    // argv is in the ANSI code page, which cannot represent every file name.
    std::filesystem::path modelPath{};
    int argumentCount{0};
    if (auto* const arguments{CommandLineToArgvW(GetCommandLineW(), &argumentCount)}) {
        if (argumentCount > 1) {
            modelPath = arguments[1];
        }
        LocalFree(arguments);
    }
    return modelPath;
#else
    return argc > 1 ? argv[1] : "";
#endif
}

}

int main(const int argc, char** argv) {
    // An optional model path can be passed on the command line; otherwise the bundled default scene is loaded.
    const auto modelPath{GetModelPath(argc, argv)};

    Game game{modelPath};

    game.Update();

    return 0;
}
