// Global game flags word. direct_to_track (app.cpp) saves and sets bit 0 of it around a launch;
// init clears it. Called by: app.
#include "game/dbgflag.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/flags.h"

u32 gGameFlags;

// Clears all bits in the global game flags at initialization.
void FlagsInit(void) {
    gGameFlags = 0;
}

// Unreached shutdown hook. Would leave the game flags word unchanged.
void FlagsShutdown(void) {}
