// A small callback-hook unit: runs an optional callback, plus empty hooks.
// Called by: kernel, spu. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"


extern "C" {

void fn_802E7770(void) {}

int CallFunctionPointer(void (*fn)(void)) {
    if (fn) {
        fn();
    }
    return 0;
}

void CallHooksBegin(void) {}

void CallHooksEnd(void) {}

}  // extern "C"
