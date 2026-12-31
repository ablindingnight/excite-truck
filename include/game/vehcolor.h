#ifndef GAME_VEHCOLOR_H
#define GAME_VEHCOLOR_H

#include "game/common.h"

// A vehicle's paint in a player's garage slot (driver.cpp owns the table; GetVehicleColor returns an entry).
struct VehicleColor {
    // Palette index the one-car list shows (PickVehicleColor sets it with trim; the garage colour pick changes it).
    s32 body;  // offset 0x0
    // Palette index saved in the score choice. The garage uses body instead when it shows the one-car list.
    s32 trim;  // offset 0x4
    // Picks the extreme version when available. PackChoice shifts this byte left by 16.
    u8 extreme;   // offset 0x8
};

#endif
