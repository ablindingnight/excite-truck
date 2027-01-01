// Startup turns off all debug options. The individual options stay off even while the master debug switch is on.
// Versus turns that switch on for its menus and races and off on exit, after any warning about a missing Wii Remote.
// Unused: a direct track start or the hidden DEBUG TRACK button would also turn on the master switch.
// Talks to: app, popwarn, flagguard, dbgflag.
#include "game/dbgflag.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/flags.h"

u32 gGameFlags;

// Turns off the master switch and all individual debug options at startup.
void FlagsInit(void) {
    gGameFlags = 0;
}

// Unused: the title screen keeps the menu loop running. Shutdown would leave the debug settings alone.
void FlagsShutdown(void) {}
