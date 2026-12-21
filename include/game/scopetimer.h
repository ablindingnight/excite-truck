#ifndef GAME_SCOPETIMER_H
#define GAME_SCOPETIMER_H
// Scoped diagnostic timer that logs slow blocks (used by groundvis and xlobj). Names unproven.
#include "game/common.h"
#include "game/kernel.h"
#include "game/log.h"

// Times a block and reports it when it runs long.
struct ScopeTimer {
    ScopeTimer(const char* n) {
        name = n;
        start = GetMilliseconds();
    }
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
