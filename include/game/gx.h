#ifndef GAME_GX_H
#define GAME_GX_H

struct VisTest;
// gx.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/drsurf.h"
#include "game/common.h"

#ifdef __cplusplus
struct GXTex;
#endif

typedef struct _GXTexObj GXTexObj;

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

void SetGxCamera(const ValMatrix* cam);
void SetGxProjection(f32 n, f32 f, f32 fovy, f32 zoom);
void SetGxRenderFlags(u32 flags);
void SetGxViewport(s32 x, s32 y, s32 w, s32 h);
void StartGxBlink(s32 x, s32 y, s32 w, s32 h);
void TakeScreenshot(const char* name, int announce);
void UpdateGxDrawState(void);
void ApplyGxBlendMode(void);
void SetGxLightDirection(const ValVec3* dir, f32 scale);
void DrawVisTestQuad(VisTest* t, f32 r, const ValVec3* c, const ValVec3* a, const ValVec3* b, u32 color);
ValVec3* GetGxLightDir(void);
int UpdateVisTest(VisTest* t, const ValVec3* p);
void DrawShadowAlphaBuffer(u32 color);
GXTexObj* GetAmbientMapTexObj(void);
GXTexObj* GetEnvMapTexObj(void);
GXTexObj* gxGetEnvATexture(void);
GXTexObj* gxGetThreeStageEnvMap(void);
GXTexObj* gxGetTwoStageEnvMap(void);
GXTexObj* gxPrepareAmbientIndirectMap(void);
GXTexObj* gxPrepareThreeStageIndirectMap(void);
GXTexObj* gxPrepareTwoStageIndirectMap(void);
void LoadGxPosMtx0(const ValMatrix* m);
void LoadTextureMatrix(int i, const f32 m[2][4]);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void ApplyGxTexState(void);
int BeginShadowAlphaPass(int);
void CleanupGraphicsAndDisplay(void);
void ClearGxFogRange(void);
void ClearIndirectTexture(void);
void DisableTextureMatrix(void);
void EnableTextureMatrix(void);
void FreeVisTest(VisTest* t);
u16* GetFramebuffer(s32* w, s32* h);
void HandleGxFifoOverflow(void);
int HasCurrentFrameBuffer(void);
void InitializeGraphicsSystem(void);
void InvertCameraMatrix(void);
void SetBoundEnvMapTex(GXTex* p);
void SetCullMode(int mode);
void SetFogRange(f32 start, f32 end, f32 depth);
void SetGxAmbientMap(GXTex* p);
void SetGxBlendMode(u16 blend);
void SetupRenderState(void);
void UpdateFrameBuffer(void);
void WaitGxFrame(void);
#ifdef __cplusplus
}
#endif

#endif
