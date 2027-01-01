// The sound system records whether a request to restart the game, return to the Wii Menu or turn off the Wii
// passed the cancellation checks. All three set the same mark. The game never reads the mark.
// Runs but does nothing: game startup and sound setup each include an empty step.
// Talks to: kernel, spu.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/callhook.h"


// Runs but does nothing: sound hardware setup and voice mixer startup each call this empty step
// before asking the game to notify the sound system of resets.
void OnDtkInit(void) {}

// Call the supplied routine if present and return zero either way.
int CallFunctionPointer(void (*fn)(void)) {
    if (fn) {
        fn();
    }
    return 0;
}

// Runs but does nothing: startup reaches this empty step before setting up files.
void CallHooksBegin(void) {}

// Unused: the title menu keeps looping, so the game never reaches this empty step after closing the file system.
void CallHooksEnd(void) {}
