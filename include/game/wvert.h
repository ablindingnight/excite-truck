#ifndef GAME_WVERT_H
#define GAME_WVERT_H
// A water surface vertex: water.cpp fills them, gndtex.cpp draws them. Moved from water.cpp. Names unproven.
#include "game/plainvec.h"

struct WVert {
    PVec pos;   // offset 0x0
    u32 color;  // offset 0xC
    f32 u;      // offset 0x10
    f32 v;      // offset 0x14
};

#endif
