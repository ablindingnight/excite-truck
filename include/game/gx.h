#ifndef GAME_GX_H
#define GAME_GX_H
// gx.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/drsurf.h"
#include "game/common.h"

#ifdef __cplusplus
typedef struct _GXRenderModeObj GXRenderModeObj;
#endif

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

extern "C" void SetGxFogColor(u8 r, u8 g, u8 b);

extern "C" void SetGxAmbientColor(u8 r, u8 g, u8 b);

extern "C" void SetGxLightColor(u8 r, u8 g, u8 b);

extern "C" void ClearGxScreen(u32 color, u8 on);

extern "C" void SetBlendMode(u32 blend);

extern "C" void SetDestinationAlpha(u8 a);

extern "C" void SetScreenshotTiles(s32 tx, s32 ty, u8 raw);

#ifdef __cplusplus
extern "C" {
#endif

void ResetGraphicsState(void);
void SetGxTevAlpha(f32 a);
void BeginGxFrame(void);
void DirtyAllGxState(void);
void FinishGxFrame(void);
GXRenderModeObj* GetGxRenderMode(void);
void SetAlphaPassState(int pass);
void SetGxAlphaUpdate(int on);
#ifdef __cplusplus
}
#endif

#endif
