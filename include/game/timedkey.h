#ifndef GAME_TIMEDKEY_H
#define GAME_TIMEDKEY_H
// What the animation keys have in common: the time they stand at (uianime's UiAnimKey, artanim's ArtKey).
// This base constructor makes UiAnimKey's implicit constructor nontrivial; array new passes its address.
// artanim's key fits the same base. Original name and ownership unproven.
#include "types.h"

struct TimedKey {
    TimedKey(void) {}
    f32 t;  // offset 0x0
};

#endif
