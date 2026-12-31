#ifndef GAME_PLAYERTIRES_H
#define GAME_PLAYERTIRES_H

#include "game/common.h"

// One of the four tire presets in gPlayerTires. Field meanings unconfirmed.
struct TireState {
    // ResetPlayerTires fills all three slots with FToK(60). InitPlayerTires sets them to zero for the driver's car.
    f32 pos[3];  // offset 0x0
    // All three slots start at 1 in both tire resets, even though the two paths give pos different values.
    f32 scl[3];  // offset 0xC
    // Unread tire setting. Reset writes 25 for all four parts and the post-race pass replaces it with 1.
    f32 a;       // offset 0x18
    // Unread value set to 35 on reset. Post-race initialization sets it to 1 while clearing the part position.
    f32 b;       // offset 0x1C
};

// The model name and four presets, written by playcar and reset by lightset.
struct PlayerTires {
    // Unread vehicle name copied from the driver's body after racing. Reset empties it by clearing the first byte.
    char name[0x20];   // offset 0x0
    // Write-only: ResetPlayerTires and InitPlayerTires fill the four presets, and no code reads them.
    TireState parts[4];   // offset 0x20
};

#endif
