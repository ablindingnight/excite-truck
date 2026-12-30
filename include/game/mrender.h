#ifndef GAME_MRENDER_H
#define GAME_MRENDER_H
// Declares the mid-level renderer API: viewport/camera setup, 2D/3D strip and rect drawing, frustum tests, draw lists.
// Implemented by mrender.cpp; used by 101 rendering, UI, HUD, and effect units.

struct DrawListWrapper;
// mrender.cpp's functions that other files call, as it defines them.
#include "game/common.h"

void SetDisplayType(int type);
s32 GetDisplayType(void);
void InitializeRenderer(void);
void ShutdownRenderState(void);
void BeginRenderFrame(void);
void FinishRenderFrame(void);
void SetupCameraOrientation(ValMatrix* cam, const ValVec3* eye, const ValVec3* target);
void SetRenderCamera(const ValMatrix* cam);
ValMatrix* GetCameraMatrix(void);
void SetRenderClearColor(u32 color);
void SetRenderViewport(int x, int y, int w, int h);
void ClearRenderScreen(int a);
void mrClearColorAndDepth(u32 color);
f32 GetDistanceToCamera(const ValVec3* point);
f32 GetSquaredDistanceToCamera(const ValVec3* point);
void GetScreenCameraFrame(ValMatrix* m);
void GetRenderCamera(ValMatrix* out);
void BeginTexturedDraw(int tex);
void BeginTexturedDrawWithMatrix(int tex, const ValMatrix* frame);
void BeginTexturedDrawWorld(int tex);
void Begin2DDraw(int tex);
void Begin2DDrawUnscaled(int tex);
void EndTexturedDraw(void);
void mrDrawIndexedColorTriangles(const void* vertices, int vertex_count, const u16* idx, int index_count);
int BeginStripDraw(int prim);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip);
void EndStripDraw(void);
void TransformWorldToScreen(const ValVec3* world_point, ValVec3* out);
f32 GetViewportAspect(void);
int IsScreenPointVisible(const ValVec3* screen_point, f32 margin);
int IsOutsideScene(void);
void BeginWeatherDraw(int tex);
void EndWeatherDraw(void);
void DrawTexturedScreenRect(int x0, int y0, int x1, int y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color);
void SetRenderToTexture(int tex, int b);
void Begin2DUntexturedDraw(void);
void End2DDraw(void);
void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color);
void FillScreen(u32 color);
void mrFullscreenAdd(u32 );
int TestSphereVisibilityDepth(const ValVec3* center, u8* clip, f32* depth, f32 radius);
int TestSphereVisibility(const ValVec3* center, u8* clip, f32 radius);
int IsSphereOnScreen(const ValVec3* center, f32 radius);
void PushCameraDepthScale(f32 scale);
void RestoreCameraProjection(void);
f32 GetEffectiveFov(void);
f32 GetCameraFovAngle(void);
void SetupCameraProjection(f32 near, f32 far, f32 fov);
void GetProjectionParams(f32* tanHalf, f32* near, f32* far, f32* sinHalf);
void SetDrawAlpha(f32 alpha);
void ResetTevAlpha(void);
u32 SetFogColor(u32 color);
u32 SetRenderAmbientColor(u32 color);
u32 SetRenderLightColor(u32 color);
f32 SetRenderLightScale(f32 scale);
void SetRenderLightDirection(const ValVec3* dir);
RVec3* GetLightDirection(void);
f32 SwapTexLodBias(f32);
f32 GetWidescreenScale(void);
int IsWidescreen(void);
int IsLetterbox(void);
int UseNarrowScreenMargins(void);
void DrawLetterboxBars(int bars);
s32 GetViewportHeight(void);
s32 GetViewportY(void);
s32 GetViewportWidth(void);
s32 GetViewportX(void);
s32 SwapCullMode(s32 mode);
int BeginShadowAlphaDraw(int color);
void EndShadowAlphaDraw(void);
DrawListWrapper* CreateMrDrawList(int maxVertices);
void DeleteMrDrawList(DrawListWrapper* draw_list);
void AddMrDrawListVertex(DrawListWrapper* draw_list, int color, int strip, f32 x, f32 y, f32 z, f32 u, f32 v);
void DrawMrDrawList(DrawListWrapper* draw_list);

extern f32 gProjectionScale;
extern u8 gWidescreenDisplay;
extern f32 gWidescreenScale;  // widescreen x stretch

// Current camera origin, shared by gate and vehicle-marker rendering.
static inline ValVec3* WatcherPos(void) { return &GetCameraMatrix()->pos; }

// Passes the position's x, y and z to the scalar overload with the same UVs, color and strip number.
template <class V> static inline void AddStripDrawVertex(const V& pos, f32 u, f32 v, u32 color, int strip) {
    AddStripDrawVertex(pos.x, pos.y, pos.z, u, v, color, strip);
}

#endif
