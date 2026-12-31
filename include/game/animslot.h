#ifndef GAME_ANIMSLOT_H
#define GAME_ANIMSLOT_H
// Animation pose slots read from the physics state packet (animobj.cpp, carmodel.cpp, wheelmod.cpp).
#include "game/common.h"

// Base pose and terrain-hint slot shared by animated world objects.
struct AnimSlot {
    // Draw pose from the physics frame (a phob's FillDrawState writes it as PhobPose::mtx); draw objects copy it.
    ValMatrix pose;  // offset 0x0
    // Draw state hint copied to the animation flags. Car effects copy it and terrain chunks read it as the ground hint.
    s16 hint;        // offset 0x30
};

// The wheel's render state, written at its offset in the frame buffer.
struct WheelPose : public AnimSlot {
    // A live loose wheel uses its source car to select that car's block of four wheel models.
    s32 car;    // offset 0x34
    // The detached wheel keeps its original corner index, which selects one of the car's four models.
    s32 index;  // offset 0x38
    // The loose wheel records angular speed about its X axis, but drawing uses only the pose matrix for rotation.
    f32 spin;   // offset 0x3C
    // A loose wheel keeps its model only after spawn and before 40 seconds have elapsed, with Y above -499.5.
    u8 live;    // offset 0x40
};

#endif
