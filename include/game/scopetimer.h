#ifndef GAME_SCOPETIMER_H
#define GAME_SCOPETIMER_H
// Scoped diagnostic timer that logs slow blocks (used by groundvis and xlobj).
#include "game/common.h"
#include "game/kernel.h"
#include "game/log.h"

// Times a block and reports it when it runs long.
struct ScopeTimer {
    // Keeps the name pointer and samples the millisecond clock. The diagnostic on scope exit is silent here.
    ScopeTimer(const char* n) {
        name = n;
        start = GetMilliseconds();
    }
    // On scope exit, sends the name and elapsed time to the silent DebugPrint only when more than 500 ms passed.
    ~ScopeTimer(void) {
        int t = GetMilliseconds() - start;
        if (t > 500) {
            DebugPrint("%s: took %dms", name, t);
        }
    }
    const char* name;  // offset 0x0
    int start;         // offset 0x4
};

#endif
