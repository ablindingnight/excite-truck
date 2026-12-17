#ifndef GAME_DBGDRAW_H
#define GAME_DBGDRAW_H
// dbgdraw.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void DrawLineSegment(const ValVec3* a, const ValVec3* b, u32 color, f32 width);
void DrawAxisIndicator(const ValMatrix* m, f32 len, f32 width);

void DrawCameraFacingTriangle(const ValVec3* pos, f32 size, u32 color);
void DrawDebugArrow(const ValVec3* pos, const ValVec3* dir, f32 size, u32 color);
void DrawDebugBox(const ValVec3* a, const ValVec3* b, f32 width, u32 c0, u32 c1);
void DrawDebugSphere(const ValVec3* pos, f32 radius, u32);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void FreeDebugGeometry(void);
void LoadDebugGeometry(void);
#ifdef __cplusplus
}
#endif

#endif
