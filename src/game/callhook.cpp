// A small callback-hook unit: runs an optional callback, plus empty hooks.
// Called by: kernel, spu. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/callhook.h"


extern "C" {

void OnDtkInit(void) {}

int CallFunctionPointer(void (*fn)(void)) {
    if (fn) {
        fn();
    }
    return 0;
}

void CallHooksBegin(void) {}

void CallHooksEnd(void) {}

}  // extern "C"
