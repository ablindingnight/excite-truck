#ifndef GAME_LIGHTWALL_H
#define GAME_LIGHTWALL_H
// lightwall.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void DrawLightWall(const ValVec3* pts, int n, u32 color, s32 tex, s32 tex2);
void DrawGateBarSegment(const ValVec3* from, const ValVec3* to, s32 tex, f32 fade, int u0, int v0, int u1, int v1);
}

#endif
