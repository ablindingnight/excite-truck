#ifndef GAME_FLAGGUARD_H
#define GAME_FLAGGUARD_H
// FlagGuard: one declaration for the units that each carried an identical copy (app, popwarn). Port ODR work,
// 2026-11-16 (samesize.py). Names unproven.
#include "game/common.h"

// Self-contained for the PC build (port ODR check, 2026-11-17).
extern u32 gGameFlags;  // the units that include this declare it the same way

class FlagGuard {
public:
    FlagGuard(void) {
        saved = gGameFlags & 1;
        gGameFlags |= 1;
    }
    ~FlagGuard(void) { gGameFlags = (gGameFlags & ~1) | saved; }
    u32 saved;
};

#endif
