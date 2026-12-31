#ifndef GAME_VEHCHOICE_H
#define GAME_VEHCHOICE_H

#include "game/common.h"

// A vehicle, trim colour and extreme choice (stats.cpp; recscreen reads them).
struct VehicleChoice {
    // The low byte of the saved choice selects the vehicle whose chassis identifies the record icon.
    s32 vehicle;  // offset 0x0
    // Bits 8 through 15 of the saved choice index that vehicle's colors for the icon tint.
    s32 color;    // offset 0x4
    bool extreme;  // offset 0x8: VehicleColor::extreme when the record was set
};

#endif
