#ifndef GAME_SHADOWLOD_H
#define GAME_SHADOWLOD_H
// Shadow LOD entry: model handle and cutoff distance (squared in wheelmod.cpp; used by carmodel and
// wheelmod).
#include "game/common.h"

struct ShadowLod {
    // Model handle for drawing a shadow volume. Car and wheel cleanup unload their own LOD handles.
    s32 model;  // offset 0x0
    // Car shadows store the distance and square it during selection. Wheel shadows store the squared distance.
    f32 dist;   // offset 0x4
};

#endif
