#ifndef GAME_OVLAYOUT_H
#define GAME_OVLAYOUT_H
// ovlayout.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

u32 LerpPackedColor(u32 a, u32 b, f32 t);
void LayoutToScreenPos(f32* ox, f32* oy, f32 x, f32 y, int just);
void DrawOverlayArc(f32 x, f32 y, f32 w, f32 h, u32 color, int segs, f32 start, f32 step, s32 tex, f32 u0,
                 f32 v0, f32 u1, f32 v1);

#ifdef __cplusplus
}
#endif

#endif
