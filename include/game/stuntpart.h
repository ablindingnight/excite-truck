#ifndef GAME_STUNTPART_H
#define GAME_STUNTPART_H

#include "game/common.h"

// Physics message 15: the airborne car's trail strength and nosedive flag.
struct StuntPowerEv {
    s32 index;
    f32 power;
    u8 hold;
};

// Physics message 17: a spinning car and the direction of its spark trail.
struct StuntSparkEv {
    s32 index;
    bool flip;
};

#endif
