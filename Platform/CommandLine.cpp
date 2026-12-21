#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    // Before the headers of the graphics libraries, which define some of its macros when they are missing.
    #include <windows.h>

    #include <shellapi.h>
#endif

#include "CommandLine.h"

std::filesystem::path CommandLine::GetModelPath([[maybe_unused]] const int argc, [[maybe_unused]] const char* const* const argv) {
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
