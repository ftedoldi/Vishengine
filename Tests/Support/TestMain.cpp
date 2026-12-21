#include "Platform/Environment.h"

#include <gmock/gmock.h>

#include <cstdlib>

#if defined(VISHENGINE_MISSING_EXIT)
    #include <process.h>
#endif

#if defined(_MSC_VER)
    #include <crtdbg.h>
#endif

#if defined(VISHENGINE_MISSING_EXIT)
// Some MinGW distributions (e.g. GCC 15.2 for msvcrt) lack these two symbols, so nothing that calls _Exit(), like
// GoogleTest, can be linked. See Tests/CMakeLists.txt.
// The names are the ones that the linker looks for: reserved, as they belong to the C library.
extern "C" {
void (*__imp__Exit)(int) = &_exit;  // NOLINT(bugprone-reserved-identifier)
void (*__imp_quick_exit)(int) = &_exit;  // NOLINT(bugprone-reserved-identifier)
}
#endif

int main(int argc, char** argv) {
#if defined(_MSC_VER)
    // A failed assert must end the test process with a message on stderr, not block it on a dialog box.
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    for ([[maybe_unused]] const int type : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {
        _CrtSetReportMode(type, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
    }
#endif

    // The tests of the GPU fail for what the validation layer says: it is on in every build type, unless who runs them says otherwise.
    if (std::getenv("VISHENGINE_VULKAN_VALIDATION") == nullptr) {
        VE::Environment::Set("VISHENGINE_VULKAN_VALIDATION", "1");
    }

    testing::InitGoogleMock(&argc, argv);
    return RUN_ALL_TESTS();
}
