#ifndef GAME_UIDRAW_H
#define GAME_UIDRAW_H
struct GTextFont;
// Base text/font/placement/scale/color/alignment, followed by scroll speed/time/margin.
extern "C" {
void CalculateScreenPosition(float*,float*,int,int);
// PROVISIONAL: relative source order of color/UV inputs; each PPC register-class argument sequence is unchanged.
void DrawTexturedQuad(float, float, float, float, long, float, float, float, float, unsigned long);

void DrawScrollingRect(float,unsigned long,int,float,float,float,float,float,float,float);
void DrawTextScrollingX(const char*,GTextFont*,float,float,float,float,unsigned long,int,float,float,float);
void DrawMarqueeText(const char*,GTextFont*,float,float,float,float,unsigned long,int,float,float,float);
void DrawTextScrollingY(const char*,GTextFont*,float,float,float,float,unsigned long,int,float,float,float);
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

#endif
