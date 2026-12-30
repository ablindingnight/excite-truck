#ifndef GAME_PLAYERTIRES_H
#define GAME_PLAYERTIRES_H

#include "game/common.h"

// One of the four tire presets in gPlayerTires. Field meanings unconfirmed.
struct TireState {
    // ResetPlayerTires fills all three slots with FToK(60). InitPlayerTires sets them to zero for the driver's car.
    f32 pos[3];  // offset 0x0
    // All three slots start at 1 in both tire resets, even though the two paths give pos different values.
    f32 scl[3];  // offset 0xC
    f32 a;       // offset 0x18
    f32 b;       // offset 0x1C
};

// The model name and four presets, written by playcar and reset by lightset.
struct PlayerTires {
    char name[0x20];   // offset 0x0
    TireState parts[4];   // offset 0x20
};

#endif
