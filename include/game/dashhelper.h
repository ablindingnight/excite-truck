#ifndef GAME_DASHHELPER_H
#define GAME_DASHHELPER_H
// dashhelper.cpp draws HUD text, boxes and rows, reports view bounds and plays menu sounds.

#include "game/gart.h"
#include "types.h"

void LoadDashFonts(const char* font);
void FreeDashText(void);
void LoadDashboardAssets(void);
void FreeDashHelper(void);
void UpdateDashHelper(void);
void DrawContinueBackground(f32 x, f32 y, f32 scale);
void DrawCenteredTextWithBackground(const char* text);
void DrawBottomCenteredText(const char* text);
void DrawFormattedString(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...);
void DrawColoredTextWithShadow(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...);
void FormatAndPrintText(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...);
void DrawFormattedTextElement(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...);
void DrawFormattedText(f32 scale, u32 color, int just, f32 x, f32 y, f32 w, const char* fmt, ...);
void DrawFormattedColoredText(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...);
void DrawPlayerMessageBox(const char* text, int player);
void ShowMessageText(const char* text, int);
void DrawTextWithBackground(int x, int y, const char* text);
f32 CalculateDashTextWidth(const char* text, f32 scale);
f32 GetDashTextHeight(f32 scale);
void DrawDashSolidRect(u32 color, f32 x, f32 y, f32 w, f32 h);
void QueueColoredRectangle(f32 x, f32 y, f32 w, f32 h, u32 color);
void DrawSpriteWithSize(gArtSet* art, int part, f32 x, f32 y, f32 w, f32 h);
void ClearDashRows(void);
void AddDashboardRow(const char* text, s32 a, s32 b, s32 type, f32 slide);
void WrapAndAddTextRows(const char* text, int type);
void AddDashboardRowC(const char* text, s32 a, s32 b, s32 c, s32 type, f32 slide);
void DrawPlayerDashRows(int player);
void DrawNiceBox(u32 color, f32 x, f32 y, f32 w, f32 h);
void DrawNineSliceBox(u32 color, f32 x, f32 y, f32 w, f32 h, gArtSet* art);
void DrawArcSegment(u32 color, int segs, s32 tex, f32 x, f32 y, f32 outerRadius, f32 innerRadius, f32 start, f32 step,
                    f32 u0, f32 v0, f32 u1, f32 v1);
void FlushDashDrawing(void);
void ClearDashDrawing(void);
void SetScreenViewports(int n);
f32 GetPlayerViewTop(int player);
f32 GetPlayerViewRight(int player);
f32 GetPlayerViewCenterX(int player);
f32 GetScreenLeft(void);
f32 GetDashScreenRight(void);
f32 GetDashScreenTop(void);
f32 GetScreenBottom(void);
f32 GetCenterX(void);
f32 GetScreenCenterY(void);
f32 GetPlayerViewRightMargin(int player);
void CreateDashSoundPlayer(void);
void DeleteDashSoundPlayer(void);
void PlayDashPressSound(void);
void PlayDashAcceptSound(void);
void UpdateDashSoundVolume(void);
char* FormatIntegerWithSuffix(s32 value, char* out);

#endif
