// Debug log: the log file, the debug print (compiled out in this build), and the
// fatal paths (ABEND / PANIC).
// The log file is "log.log". Talks to: file, version.
// LogBuildInfo tries to create log.log on disc. The disc rejects the request,
// so CloseLogFile has no handle to close. DebugPrint reaches the empty
// DebugVPrint. GamePanic still calls Abend.
#include "game/common.h"
#include "game/file.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <stdarg.h>
#include "game/version.h"

extern "C" {
  // open file
void exit(int code);
}


int gLogFile = -1;

// Discards the message, arguments and prefix. GamePanic still calls Abend after the silent log call.
void DebugVPrint(const char* fmt, va_list args, const char* prefix) {}


// KernelInit attempts to create log.log on the read-only disc. Debug printing does nothing.
// LogBuildInfo returns 1 even though creation fails.
int LogBuildInfo(void) {
    gLogFile = FileCreate("log.log");
    DebugPrint("========================================================");
    DebugPrint("%s", GetBuildString());
    DebugPrint("========================================================");
    return 1;
}

// Closes the log handle unless it is -1 and restores the -1 sentinel.
void CloseLogFile(void) {
    if (gLogFile != -1) {
        FileClose(&gLogFile);
        gLogFile = -1;
    }
}

// Forwards the format and arguments to DebugVPrint with no prefix. That routine produces no output in this build.
void DebugPrint(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    DebugVPrint(fmt, args, 0);
    va_end(args);
}

// Calls DebugPrint with the message, then attempts a volatile zero store at address zero before an endless loop.
void Abend(const char* msg) {
    DebugPrint("ABEND: %s", msg);
    *(volatile int*)0 = 0;
    for (;;) {
    }
}

// Fatal error path for callers including AchSchedule and WorldMorph_ASE.
// Passes the arguments to the empty DebugVPrint before calling Abend.
void GamePanic(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    DebugVPrint(fmt, args, "PANIC: ");
    Abend("PANIC");
    exit(-1);
    va_end(args);
}
