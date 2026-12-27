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

void CloseLogFile(void) {
    if (gLogFile != -1) {
        FileClose(&gLogFile);
        gLogFile = -1;
    }
}

void DebugPrint(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    DebugVPrint(fmt, args, 0);
    va_end(args);
}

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
