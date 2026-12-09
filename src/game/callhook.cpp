// A small unit (0x802E7770-0x802E77B8): runs an optional callback, plus empty hooks. Names are guesses.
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

void fn_802E77A8(void) {}

void fn_802E77AC(void) {}

}  // extern "C"
