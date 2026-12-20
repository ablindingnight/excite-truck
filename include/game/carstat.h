#ifndef GAME_CARSTAT_H
#define GAME_CARSTAT_H
// Displayed vehicle stat bars read from carstats.cpp by garage and mroll. Names are guesses.
#include "game/common.h"
#include "game/bink_internal.h"

// One named vehicle stat entry (name and 0..10 rating).
struct CarStat {
    const char* name;  // offset 0x0
    s32 value;         // offset 0x4
};

// A chassis and its five displayed stats (carstats.cpp's table; garage and mroll read it).
struct CarStats {
    const char* chassis;  // offset 0x0
    CarStat stats[5];     // offset 0x4
};

#endif
