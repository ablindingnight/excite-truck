// Global game flags word. direct_to_track (app.cpp) saves and sets bit 0 of it around a launch;
// init clears it. Called by: app. Names are guesses.
#include "game/dbgflag.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/flags.h"

u32 gGameFlags;

void FlagsInit(void) {
    gGameFlags = 0;
}

void FlagsShutdown(void) {}
