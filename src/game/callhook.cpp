// A small callback-hook unit: runs an optional callback, plus empty hooks.
// Called by: kernel, spu.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/callhook.h"


void OnDtkInit(void) {}

// Invokes fn when non-null and returns 0.
int CallFunctionPointer(void (*fn)(void)) {
    if (fn) {
        fn();
    }
    return 0;
}

void CallHooksBegin(void) {}

void CallHooksEnd(void) {}
