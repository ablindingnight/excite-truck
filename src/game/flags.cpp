// Global game flags word (0x8000D7D8-0x8000D7F0). direct_to_track (app.cpp) saves and sets bit 0 of
// it around a launch; init clears it. Names are guesses.
#include "game/dbgflag.h"
#include "game/common.h"
#include "game/moduletag.h"

u32 gGameFlags;

void FlagsInit(void) {
    gGameFlags = 0;
}

void FlagsShutdown(void) {}
