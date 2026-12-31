#ifndef GAME_CARSTAT_H
#define GAME_CARSTAT_H
// Displayed vehicle stat bars read from carstats.cpp by garage and mroll.
#include "game/common.h"

// One named vehicle stat entry (name and 0..10 rating).
struct CarStat {
    // The table supplies numbered labels from speed through grip. Loading stops at a missing name or value.
    const char* name;  // offset 0x0
    s32 value;         // offset 0x4
};

// A chassis and its five displayed stats (carstats.cpp's table; garage and mroll read it).
struct CarStats {
    // Case-insensitive lookup key for the car's stat table. A missing match calls GamePanic.
    const char* chassis;  // offset 0x0
    // The stat_name_N / stat_value_N pairs from N = 1 (zeroed first); the car picker's stat bars show the values.
    CarStat stats[5];     // offset 0x4
};

#endif
