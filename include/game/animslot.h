#ifndef GAME_ANIMSLOT_H
#define GAME_ANIMSLOT_H
// AnimSlot: one declaration for the units that each carried an identical copy (animobj, carmodel, wheelmod). Port ODR work,
// 2026-11-16 (samesize.py). Names unproven.
#include "game/common.h"

// An animation slot.
struct AnimSlot {
    ValMatrix frame;  // offset 0x0
    s16 flags;    // offset 0x30
};

// The wheel's render state, written at its offset in the frame buffer.
struct WheelPose {
    ValMatrix mtx;   // offset 0x0
    s16 hint;   // offset 0x30
    s32 car;    // offset 0x34
    s32 index;  // offset 0x38
    f32 spin;   // offset 0x3C
    u8 live;    // offset 0x40
};

#endif
