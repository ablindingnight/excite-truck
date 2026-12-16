#ifndef GAME_MRENDER_H
#define GAME_MRENDER_H

struct DrawListWrapper;
// mrender.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern f32 gProjectionScale;

extern u8 gWidescreenDisplay;

extern f32 gWidescreenScale;  // widescreen x stretch

#ifdef __cplusplus
extern "C" {
#endif

void EndTexturedDraw(void);
void BeginTexturedDrawWorld(int tex);
ValMatrix* GetCameraMatrix(void);
void SetRenderCamera(const ValMatrix* cam);
void mrDrawIndexedColorTriangles(const void* vertices, int vertex_count, const u16* idx, int index_count);
void SetupCameraProjection(f32 near, f32 far, f32 fov);
void ResetTevAlpha(void);
int BeginStripDraw(int prim);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip);
void EndStripDraw(void);
void BeginTexturedDrawWithMatrix(int tex, const ValMatrix* frame);
void ClearRenderScreen(int a);
u32 SetRenderLightColor(u32 color);
u32 SetRenderAmbientColor(u32 color);
void SetRenderViewport(int x, int y, int w, int h);
int IsWidescreen(void);
void SetDrawAlpha(f32 alpha);
f32 SwapTexLodBias(f32);
void SetRenderClearColor(u32 color);
void BeginRenderFrame(void);
void FinishRenderFrame(void);
u32 SetFogColor(u32 color);
void Begin2DDraw(int tex);
void FillScreen(u32 color);
void GetProjectionParams(f32* tanHalf, f32* near, f32* far, f32* sinHalf);
void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color);
void SetRenderToTexture(int tex, int b);
s32 SwapCullMode(s32 mode);
void PushCameraDepthScale(f32 scale);
void RestoreCameraProjection(void);
f32 SetRenderLightScale(f32 scale);
void GetRenderCamera(ValMatrix* out);
void Begin2DUntexturedDraw(void);
void DrawLetterboxBars(int bars);
void End2DDraw(void);
f32 GetWidescreenScale(void);

int BeginShadowAlphaDraw(int color);
void BeginTexturedDraw(int tex);
void CopyScreenTexture(void);

s32 GetDisplayType(void);
s32 GetViewportHeight(void);
s32 GetViewportWidth(void);
int IsLetterbox(void);
int IsOutsideScene(void);

void SetDisplayType(int type);
void Begin2DDrawUnscaled(int tex);
void BeginWeatherDraw(int tex);
void DrawTexturedScreenRect(int x0, int y0, int x1, int y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color);
void EndWeatherDraw(void);

f32 GetCameraFovAngle(void);
f32 GetEffectiveFov(void);
void GetScreenCameraFrame(ValMatrix* m);
f32 GetViewportAspect(void);
s32 GetViewportX(void);
s32 GetViewportY(void);

void InitializeRenderer(void);

void ShutdownRenderState(void);
int UseNarrowScreenMargins(void);
void mrClearColorAndDepth(u32 color);
void mrFullscreenAdd(u32 color);

f32 GetDistanceToCamera(const ValVec3* point);
f32 GetSquaredDistanceToCamera(const ValVec3* point);

void SetRenderLightDirection(const ValVec3* dir);

#ifdef __cplusplus
}
#endif

// Current camera origin, shared by gate and vehicle-marker rendering.
static inline ValVec3* WatcherPos(void) { return &GetCameraMatrix()->pos; }

#ifdef __cplusplus
extern "C" {
#endif
RVec3* GetLightDirection(void);
void TransformWorldToScreen(const ValVec3* world_point, ValVec3* out);
int IsScreenPointVisible(const ValVec3* screen_point, f32 margin);
int IsSphereOnScreen(const ValVec3* center, f32 radius);
int TestPointVisibility(const ValVec3* center, u8* visible, f32* depth, f32 radius);
int TestSphereVisibility(const ValVec3* center, u8* visible, f32 radius);
void AddMrDrawListVertex(DrawListWrapper* draw_list, int a, int b, f32 x, f32 y, f32 z, f32 s, f32 t);
DrawListWrapper* CreateMrDrawList(int id);
void DeleteMrDrawList(DrawListWrapper* draw_list);
void DrawMrDrawList(DrawListWrapper* draw_list);
void SetupCameraOrientation(ValMatrix* cam, const ValVec3* eye, const ValVec3* target);
#ifdef __cplusplus
}
#endif

#endif
