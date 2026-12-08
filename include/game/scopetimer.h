#ifndef GAME_SCOPETIMER_H
#define GAME_SCOPETIMER_H
// ScopeTimer: one declaration for the units that each carried an identical copy (groundvis, xlobj). Port ODR work,
// 2026-11-16 (samesize.py). Names unproven.
#include "game/common.h"

// Self-contained for the PC build (port ODR check, 2026-11-17).
extern "C" int GetMilliseconds(void);                  // milliseconds
extern "C" void DebugPrint(const char* fmt, ...);  // warning print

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
