#ifndef GAME_UIDRAW_H
#define GAME_UIDRAW_H
struct GTextFont;
// Base text/font/placement/scale/color/alignment, followed by scroll speed/time/margin.
extern "C" {
void CalculateScreenPosition(float* x,float* y,int lx,int ly);
// PROVISIONAL: relative source order of color/UV inputs; each PPC register-class argument sequence is unchanged.
void DrawTexturedQuad(float x, float y, float w, float h, long tex, float u0, float v0, float u1, float v1, unsigned long color);

void DrawScrollingRect(float x,unsigned long color,int flags,float y,float z,float w,float h,float speed,float t,float margin);
void DrawTextScrollingX(const char* text,GTextFont* font,float x,float y,float a,float scale,unsigned long color,int align,float speed,float t,float margin);
void DrawMarqueeText(const char* text,GTextFont* font,float x,float y,float a,float scale,unsigned long color,int align,float speed,float t,float margin);
void DrawTextScrollingY(const char* text,GTextFont* font,float x,float y,float a,float scale,unsigned long color,int align,float speed,float t,float margin);
}
// uidraw.cpp's functions, as it defines them.
#include "game/common.h"
#ifdef __cplusplus
extern "C" {
#endif

// The menus' fixed camera: 365 in front of the screen plane, looking at it. Name unproven.
void ResetTransformMatrix(ValMatrix* xform);
void DrawLoadingScreenElements(const ValMatrix* camera_frame);
void FinishUIFrame(void);
void UpdateUIPulse(int real);
void GetUIPulseGlow(u8* alpha, f32* grow, u32* color, int real);
u32 ApplyTopUIAlpha(u32 color);

#ifdef __cplusplus
}
#endif

extern "C" void SetUIPulseEnabled(int on);

#ifdef __cplusplus
extern "C" {
#endif
void DrawColoredQuad(u32 color, f32 x0, f32 y0, f32 x1, f32 y1, f32 z);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void CalculateScreenMargins(int* top, int* bottom, int* left, int* right);
void CleanupUIResources(void);
char* FormatNumberWithCommas(char* buf, int size, u32 value);
void GetUIHighlightColor(u32* color);
f32 GetUIPulse(int real);
void InitializeUIDrawingContext(void);
#ifdef __cplusplus
}
#endif

#endif
