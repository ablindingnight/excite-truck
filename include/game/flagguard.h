#ifndef GAME_FLAGGUARD_H
#define GAME_FLAGGUARD_H
// Scoped RAII guard that sets bit 0 of gGameFlags and restores it on exit (used by app and popwarn).
#include "game/dbgflag.h"
#include "game/common.h"

// Local guard used by direct_to_track and MenuDoDemo. Sets bit zero of gGameFlags and restores just that bit on exit.
class FlagGuard {
public:
    // Saves and sets bit 0. No other bit is set in this build, so all current DbgFlag tests still return false.
    FlagGuard(void) {
        saved = gGameFlags & 1;
        gGameFlags |= 1;
    }
    // Restores flag 1 on scope exit. No game code sets any other bits in gGameFlags.
    ~FlagGuard(void) { gGameFlags = (gGameFlags & ~1) | saved; }
    // Bit 0 of gGameFlags when the guard began (0 or 1); the destructor puts that bit back.
    u32 saved;
};

#endif
