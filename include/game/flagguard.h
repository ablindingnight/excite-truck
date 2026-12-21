#ifndef GAME_FLAGGUARD_H
#define GAME_FLAGGUARD_H
// Scoped RAII guard that sets bit 0 of gGameFlags and restores it on exit (used by app and popwarn).
// Names unproven.
#include "game/dbgflag.h"
#include "game/common.h"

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
