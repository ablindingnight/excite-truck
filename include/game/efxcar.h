#ifndef GAME_EFXCAR_H
#define GAME_EFXCAR_H

// Existing effects-manager snapshot shared with its real effect consumers.
// Field names remain reconstructed; unknown wheel flags retain their old names.
#include "game/common.h"

struct EfxWheel {
    Vec pos;    // offset 0x0
    Vec v0C;    // offset 0xC
    Vec v18;    // offset 0x18
    f32 f24;    // offset 0x24
    f32 f28;    // offset 0x28
    s32 i2C;    // offset 0x2C
    u8 b30;     // offset 0x30
    f32 tire_radius;    // offset 0x34
    s32 i38;    // offset 0x38
};

// Pose uses the existing constructor-less canonical matrix.
// Per-frame snapshot of a car for the effects.
struct EfxCar {
    EfxCar(void);
    PlainValMatrix m; // offset 0x0
    s16 hint;        // offset 0x30
    ValVec3 vel;     // offset 0x34
    ValVec3 dir;     // offset 0x40
    f32 height;      // offset 0x4C
    f32 speed;       // offset 0x50
    f32 f54;         // offset 0x54
    f32 boost;       // offset 0x58
    s32 state;       // offset 0x5C
    s32 i60;         // offset 0x60
    s32 i64;         // offset 0x64
    u32 flags;       // offset 0x68
    s32 i6C;         // offset 0x6C
    EfxWheel wheels[4];  // offset 0x70
};

extern "C" EfxCar* GetEfxCar(s32 i);

#endif
