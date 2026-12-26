#ifndef GAME_GX_H
#define GAME_GX_H
// Declares the GX graphics driver API: frame begin/finish, render flags, fog/lights, matrices, screenshots, vis tests.
// Implemented by gx.cpp; used by 33 renderer, camera, model, and effect units.

struct VisTest;
// gx.cpp's functions that other files call, as it defines them.
#include "game/drsurf.h"
#include "game/common.h"

struct GXTex;

typedef struct _GXTexObj GXTexObj;

typedef struct _GXRenderModeObj GXRenderModeObj;

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
void fn_802D08C4(u8 on);
}

void StartGxBlink(s32 x, s32 y, s32 w, s32 h);
void InitializeGraphicsSystem(void);
int HasCurrentFrameBuffer(void);
void CleanupGraphicsAndDisplay(void);
void BeginGxFrame(void);
void FinishGxFrame(void);
void WaitGxFrame(void);
void ResetGraphicsState(void);
void DirtyAllGxState(void);
void SetGxRenderFlags(u32 flags);
void* AllocDynData(u32 size);
void SetBlendMode(u32 blend);
void SetGxFogColor(u8 r, u8 g, u8 b);
void SetFogRange(f32 start, f32 end, f32 depth);
void SetGxTevAlpha(f32 a);
void SetGxAmbientColor(u8 r, u8 g, u8 b);
void SetGxLightColor(u8 r, u8 g, u8 b);
void SetGxLightDirection(const ValVec3* dir, f32 scale);
void SetGxViewport(s32 x, s32 y, s32 w, s32 h);
void ClearGxScreen(u32 color, u8 on);
void SetGxProjection(f32 n, f32 f, f32 fovy, f32 zoom);
void SetGxCamera(const ValMatrix* cam);
void SetGxAmbientMap(GXTex* p);
s32 AddLightSet(const ValMatrix* view);  // a light set for things drawn at this pose; returns its number
void UseGxLightSet(u32 set);
void TakeScreenshot(const char* name, int announce);
void SetScreenshotTiles(s32 tx, s32 ty, u8 raw);
void SetCullMode(int mode);
void SetAlphaPassState(int pass);
void UpdateGxDrawState(void);
void ApplyGxTexState(void);
ValVec3* GetGxLightDir(void);
GXRenderModeObj* GetGxRenderMode(void);
void InvertCameraMatrix(void);
void LoadGxPosMtx0(const ValMatrix* m);
u16* GetFramebuffer(s32* w, s32* h);
void UpdateFrameBuffer(void);
void SetGxAlphaUpdate(int on);
void SetDestinationAlpha(u8 a);
void SetBoundEnvMapTex(GXTex* p);
GXTexObj* GetAmbientMapTexObj(void);
GXTexObj* GetEnvMapTexObj(void);
GXTexObj* gxGetThreeStageEnvMap(void);
GXTexObj* gxGetTwoStageEnvMap(void);
GXTexObj* gxPrepareAmbientIndirectMap(void);
GXTexObj* gxPrepareTwoStageIndirectMap(void);
GXTexObj* gxPrepareThreeStageIndirectMap(void);
GXTexObj* gxGetEnvATexture(void);
void ApplyGxBlendMode(void);
int BeginShadowAlphaPass(int);
void SetupRenderState(void);
void ResetGxState(void);
void DrawShadowAlphaBuffer(u32 color);
void FreeVisTest(VisTest* t);
int UpdateVisTest(VisTest* t, const ValVec3* p);
void DrawVisTestQuad(VisTest* t, f32 r, const ValVec3* c, const ValVec3* a, const ValVec3* b, u32 color);
void ClearGxFogRange(void);
void EnableTextureMatrix(void);
void DisableTextureMatrix(void);
void LoadTextureMatrix(int i, const f32 m[2][4]);
void HandleGxFifoOverflow(void);
void ClearIndirectTexture(void);
void SetScanlineEffect(u8 on);
int IsTakingScreenshot(void);
void SetGxBlendMode(u16 blend);
void LoadGxPositionMatrix(const ValMatrix* m, int slot);
VisTest* AllocateVisibilityTest(void*, f32 rate);
void DrawVisibilityTest(void*);
void SetGxVideoModeIndex(u32);
void ShutdownGxVideo(void);
void* AllocFrameData(u32 size);

extern u8 gGxAlphaRef;
extern s32 gGxFrame;
extern u32 gGxRenderFlags;  // render flags
extern RVec3 gBoneVectors[81];
extern ValMatrix gGxModelMatrix;
extern ValMatrix gGxCamera;
extern ValVec3 gGxCameraSide;
extern s32 gLastFinishedFrame;
extern f32 gGxPositionMatrix[4][4];
extern f32 gDMADrawTime;
extern u8 gGxResetCurrentMtx;
extern u32 gGxDirtyBits;
extern u8 gGxLightingOn;
extern u32 gGxTevColor2;

#endif
