#ifndef GAME_DBGDRAW_H
#define GAME_DBGDRAW_H
// dbgdraw.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void DrawLineSegment(const ValVec3* a, const ValVec3* b, u32 color, f32 width);
void DrawDebugSphere(const ValVec3* pos, f32 radius, u32);
void DrawAxisIndicator(const ValMatrix* frame, f32 length, f32 width);

#ifdef __cplusplus
}
#endif

#endif
