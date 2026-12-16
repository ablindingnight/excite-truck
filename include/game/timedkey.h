#ifndef GAME_TIMEDKEY_H
#define GAME_TIMEDKEY_H
// What the animation keys have in common: the time they stand at (uianime's UiAnimKey, artanim's ArtKey).
// uianime needs the constructor: its array new passes a real UiAnimKey constructor, which the compiler only makes
// when a base or member has one. artanim's key fits the same base. Name unproven.
#include "types.h"

struct TimedKey {
    TimedKey(void) {}
    f32 t;  // offset 0x0
};

#endif
