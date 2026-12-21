#ifndef GAME_LERPMTX_H
#define GAME_LERPMTX_H
// Linear interpolation of 3x4 transform frames and physics-to-draw pose blending (panelvol, wheel, mutphob, ball).
#include "game/common.h"
#include "game/rmtx.h"
#include "game/floatops.h"

/* Helper name unproven */
template <class Frame> static inline void LerpMtx(Frame* out, const Frame* a, const Frame* b, f32 t) {
    f32* d = (f32*)out;
    const f32* x = (const f32*)a;
    const f32* y = (const f32*)b;
    for (int i = 0; i < 12; i++) {
        *d++ = Lerp(*x++, *y++, t);
    }
}

// Use the current physics pose directly at the end of the tick.
template <class Frame>
static inline void InterpolateDrawPose(Frame& out, const Frame& prev, const Frame& world, f32 alpha) {
    if (FAbs(alpha - 1.0f) <= __float_epsilon[0]) {
        out = world;
    } else {
        Frame m;
        LerpMtx(&m, &prev, &world, alpha);
        out = m;
    }
}

#endif
