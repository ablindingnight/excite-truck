// A small callback-hook unit: runs an optional callback, plus empty hooks.
// Called by: kernel, spu.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/callhook.h"


// Both sound setup paths pass through this empty hook before InitDtk registers the reset callback.
void OnDtkInit(void) {}

// Invokes fn when non-null and returns 0.
int CallFunctionPointer(void (*fn)(void)) {
    if (fn) {
        fn();
    }
    return 0;
}

// Kernel startup calls this before file setup. Function callbacks need no shared state initialized here.
void CallHooksBegin(void) {}

// Runs after file shutdown. The direct callback helper has no registration list to release.
void CallHooksEnd(void) {}
