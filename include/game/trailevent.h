#ifndef GAME_TRAILEVENT_H
#define GAME_TRAILEVENT_H

#include "game/common.h"

// Physics message 5, emitted by collision response and read by terrain trails.
struct TrailEvent {
    ValVec3 pos;     // offset 0x0
    RVec3 vel;     // offset 0xC
    RVec3 dir;     // offset 0x18
    f32 force;    // offset 0x24
    s32 who;      // offset 0x28
    s32 surface;  // offset 0x2C
};

#endif
