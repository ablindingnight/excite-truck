// Discards debug messages and stops the game on fatal errors.
// At startup the game tries to create log.log on the read-only game disc. Creation fails,
// but the game reports success to the startup code and continues.
// Runs but does nothing: the debug printer discards messages, including build details and fatal error text.
// On a fatal error the game tries to write zero to memory address zero.
// If the write returns, the game loops forever.
// Unused: the exit request would end the program, but the game never gets past the fatal stop.
// Talks to: kernel, file, filecd, version.
#include "game/common.h"
#include "game/file.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <stdarg.h>
#include "game/version.h"

extern "C" {
  // Unused: the game would request an error exit after the fatal stop, which never returns.
void exit(int code);
}


int gLogFile = -1;

// Runs but does nothing: discards both the message and any prefix.
void DebugVPrint(const char* fmt, va_list args, const char* prefix) {}


// Try to create log.log and print the build details. Report success even though the disc refuses
// to create the file and the debug printer discards the text.
int LogBuildInfo(void) {
    gLogFile = FileCreate("log.log");
    DebugPrint("========================================================");
    DebugPrint("%s", GetBuildString());
    DebugPrint("========================================================");
    return 1;
}

// Unused: the title screen loop never returns to shutdown. This step would find no log file to close.
void CloseLogFile(void) {
    if (gLogFile != -1) {
        FileClose(&gLogFile);
        gLogFile = -1;
    }
}

// Runs but does nothing: sends the message to the silent printer.
void DebugPrint(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    DebugVPrint(fmt, args, 0);
    va_end(args);
}

// Discard the message and try to write zero to memory address zero.
// If the write returns, loop forever.
void Abend(const char* msg) {
    DebugPrint("ABEND: %s", msg);
    *(volatile int*)0 = 0;
    for (;;) {
    }
}

// Discard the fatal error text, then stop the game.
void GamePanic(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    DebugVPrint(fmt, args, "PANIC: ");
    Abend("PANIC");
    exit(-1);
    va_end(args);
}
