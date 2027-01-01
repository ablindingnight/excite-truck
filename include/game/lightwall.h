#ifndef GAME_LIGHTWALL_H
#define GAME_LIGHTWALL_H
// Light pillars for gates and the Tutorial finish line, plus the bar marking a possible tenth gate.
#include "game/common.h"

void DrawLightWall(const ValVec3* pts, int n, u32 color, s32 tex, s32 tex2);
void DrawGateBarSegment(const ValVec3* from, const ValVec3* to, s32 tex, f32 fade, int u0, int v0, int u1, int v1);

#endif
