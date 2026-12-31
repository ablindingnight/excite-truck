#ifndef GAME_TIMEDKEY_H
#define GAME_TIMEDKEY_H
// What the animation keys have in common: the time they stand at (uianime's UiAnimKey, artanim's ArtKey).
#include "types.h"

struct TimedKey {
    // Key time in seconds from the animation's start (uianime "t"; artanim adds the key times up).
    f32 t;  // offset 0x0
};

#endif
