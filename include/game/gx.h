#ifndef GAME_GX_H
#define GAME_GX_H
// gx.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern u8 gGxAlphaRef;

extern s32 gGxFrame;

extern u32 gGxRenderFlags;  // render flags

extern RVec3 gBoneVectors[81];

#ifdef __cplusplus
extern "C" {
#endif

int IsTakingScreenshot(void);
void ResetGxState(void);
s32 AddLightSet(const ValMatrix* view);  // a light set for things drawn at this pose; returns its number
void UseGxLightSet(u32 set);
void*AllocDynData(u32 size);
void SetScanlineEffect(u8 on);

#ifdef __cplusplus
}
#endif

#endif
