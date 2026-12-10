// String helpers (0x801345D8-0x8013471C, "strfunc:" in its message): a bounded sprintf that warns on
// overflow, and a bounded copy that turns spaces into underscores. Names are guesses.
// Main functions: SafeSprintf, CopyWithUnderscores. Used to build file and resource names.
#include "game/common.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include <stdarg.h>

extern "C" {
int vsprintf(char* s, const char* fmt, va_list args);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
}


extern "C" {

void SafeSprintf(char* buf, int size, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int n = vsprintf(buf, fmt, args);
    if (n >= size) {
        GamePanic("strfunc: buffer overflow (%d > %d)", n + 1, size);
    }
    buf[size - 1] = 0;
}

void CopyWithUnderscores(char* dst, int size, const char* src) {
    int i;
    for (i = 0; i < size && src[i]; i++) {
        dst[i] = src[i] == ' ' ? '_' : src[i];
    }
    dst[size - 1 < i ? size - 1 : i] = 0;
}

}  // extern "C"
