// The entry point of a test executable, in place of Catch2's own main: F4CF::test_main, which the framework's
// test executables and a mod's link.

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <crtdbg.h>
#include <cstdlib>
#include <windows.h>

#include <catch2/catch_session.hpp>

namespace
{
    /**
     * Has a failed assert, an abort and a crash print to stderr and end the process, where Windows would open a dialog and
     * hold the test run until someone clicks it: as a linked test that calls the game does. Not under a debugger, which
     * those dialogs hand over to.
     */
    void reportErrorsToStderr()
    {
        if (IsDebuggerPresent()) {
            return;
        }
        _set_error_mode(_OUT_TO_STDERR);
        _set_abort_behavior(0, _CALL_REPORTFAULT);
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        for ([[maybe_unused]] const int type : { _CRT_ASSERT, _CRT_ERROR }) {
            // nothing in a Release build, whose runtime has no debug reports
            _CrtSetReportMode(type, _CRTDBG_MODE_FILE);
            _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
        }
    }
}

/**
 * Runs Catch2 with every test tagged by its file's name ("[#ConfigFileTests]"), as -# would, so the discovery of
 * f4cf_discover_tests_by_folder can pick one folder's tests. The command line is applied after, so it has the last word.
 */
int main(const int argc, char* argv[])
{
    reportErrorsToStderr();

    Catch::Session session;
    session.configData().filenamesAsTags = true;

    if (const int result = session.applyCommandLine(argc, argv); result != 0) {
        return result;
    }
    return session.run();
}
