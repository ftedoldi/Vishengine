#include <gmock/gmock.h>

#include <cstdlib>

#if defined(_MSC_VER)
    #include <crtdbg.h>
#endif

int main(int argc, char** argv) {
#if defined(_MSC_VER)
    // A failed assert must end the test process with a message on stderr, not block it on a dialog box.
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    for (const int type : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {
        _CrtSetReportMode(type, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
    }
#endif

    testing::InitGoogleMock(&argc, argv);
    return RUN_ALL_TESTS();
}
