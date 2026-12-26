#ifndef GAME_VEHCHOICE_H
#define GAME_VEHCHOICE_H

#include "game/common.h"

// A vehicle, trim colour and extreme choice (stats.cpp; recscreen reads them).
struct VehicleChoice {
    s32 vehicle;  // offset 0x0
    s32 color;    // offset 0x4
    bool extreme;  // offset 0x8: VehicleColor::extreme when the record was set
};

#endif
