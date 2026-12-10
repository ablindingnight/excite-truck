// Debug log (0x802E3028-0x802E321C): the log file, the debug print (compiled out in this build), and the
// fatal paths (ABEND / PANIC). Names are guesses apart from the strings.
// The log file is "log.log". Talks to: file, version.
#include "game/common.h"
#include "game/moduletag.h"
#include <stdarg.h>

extern "C" {
s32 FileCreate(const char* name);  // open file
void FileClose(s32* f);           // close file
void exit(int code);
}

const char* GetBuildString(void);

s32 gLogFile = -1;

extern "C" {

void DebugVPrint(const char* fmt, va_list args, const char* prefix) {}

void DebugPrint(const char* fmt, ...);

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

void GamePanic(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    DebugVPrint(fmt, args, "PANIC: ");
    Abend("PANIC");
    exit(-1);
    va_end(args);
}

}  // extern "C"
