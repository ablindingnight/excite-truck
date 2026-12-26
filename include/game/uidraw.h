#ifndef GAME_UIDRAW_H
#define GAME_UIDRAW_H
// uidraw.cpp draws scrolling text and coloured or textured quads for the menus and HUD.
// It also tracks the pulse, calculates margins and formats numbers with commas.
struct GTextFont;

// uidraw.cpp's functions, as it defines them.
#include "game/common.h"

void InitializeUIDrawingContext(void);
void CleanupUIResources(void);
void DrawScrollingRect(float x, unsigned long color, int flags, float y, float z, float w, float h, float speed,
                       float t, float margin);
void DrawTextScrollingX(const char* text, GTextFont* font, float x, float y, float a, float scale, unsigned long color,
                        int align, float speed, float t, float margin);
void DrawMarqueeText(const char* text, GTextFont* font, float x, float y, float a, float scale, unsigned long color,
                     int align, float speed, float t, float margin);
void DrawTextScrollingY(const char* text, GTextFont* font, float x, float y, float a, float scale, unsigned long color,
                        int align, float speed, float t, float margin);
void DrawColoredQuad(u32 color, f32 x0, f32 y0, f32 x1, f32 y1, f32 z);
void BeginUIFrame(const ValMatrix* camera_frame);
void FinishUIFrame(void);
// The menus' fixed camera: 365 in front of the screen plane, looking at it.
void ResetTransformMatrix(ValMatrix* xform);
u32 ApplyTopUIAlpha(u32 color);
// Base text/font/placement/scale/color/alignment, followed by scroll speed/time/margin.
void CalculateScreenPosition(float* x, float* y, int lx, int ly);
void UpdateUIPulse(int real);
f32 GetUIPulse(int real);
void GetUIHighlightColor(u32* color);
void GetUIPulseGlow(u8* alpha, f32* grow, u32* color, int real);
void SetUIPulseEnabled(int on);
void CalculateScreenMargins(int* top, int* bottom, int* left, int* right);
// Color and UV inputs; their order in the list is unproven.
void DrawTexturedQuad(float x, float y, float w, float h, long tex, float u0, float v0, float u1, float v1,
                      unsigned long color);
char* FormatNumberWithCommas(char* buf, int size, u32 value);
void UIDrawStrippedOverlay(void);
extern u8 gUIStrippedOverlayEnabled;

#endif
