#ifndef GAME_ANIMSLOT_H
#define GAME_ANIMSLOT_H
// Animation pose slots read from the physics state packet (animobj.cpp, carmodel.cpp, wheelmod.cpp).
#include "game/common.h"

// Base pose and terrain-hint slot shared by animated world objects.
struct AnimSlot {
    ValMatrix pose;  // offset 0x0
    // Draw state hint copied to the animation flags. Car effects copy it and terrain chunks read it as the ground hint.
    s16 hint;        // offset 0x30
};

// The wheel's render state, written at its offset in the frame buffer.
struct WheelPose : public AnimSlot {
    s32 car;    // offset 0x34
    s32 index;  // offset 0x38
    f32 spin;   // offset 0x3C
    u8 live;    // offset 0x40
};

#endif
