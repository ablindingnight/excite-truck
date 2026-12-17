#ifndef GAME_DASHHELPER_H
#define GAME_DASHHELPER_H

#include "game/gart.h"
#include "types.h"

extern "C" {
void DrawSpriteWithSize(gArtSet* art, int part, f32 x, f32 y, f32 w, f32 h);
// The art set comes last: loading's two callers load the width constant before the art pointer (FACTS 2026-11-17 14:00).
void DrawNineSliceBox(u32 color, f32 x, f32 y, f32 w, f32 h, gArtSet* art);
}

#ifdef __cplusplus
extern "C" {
#endif

void FlushDashDrawing(void);
void DrawFormattedString(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...);
void UpdateDashHelper(void);
f32 CalculateDashTextWidth(const char* text, f32 scale);
void QueueColoredRectangle(f32 x, f32 y, f32 w, f32 h, u32 color);
void DrawColoredTextWithShadow(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...);
f32 GetScreenBottom(void);
void PlayDashSounds(void);

void DrawNiceBox(u32 color, f32 x, f32 y, f32 w, f32 h);
void DrawPlayerDashRows(int player);
void FormatAndPrintText(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...);
f32 GetCenterX(void);
f32 GetDashScreenTop(void);
f32 GetPlayerViewCenterX(int player);
f32 GetPlayerViewRight(int player);
f32 GetPlayerViewTop(int player);

f32 GetScreenCenterY(void);
f32 GetScreenLeft(void);
void WrapAndAddTextRows(const char* text, int type);
void AddDashboardRow(const char* text, s32 a, s32 b, s32 type, f32 slide);
void AddDashboardTextRow(const char* text, s32 a, s32 b, s32 c, s32 type, f32 slide);
void ClearDashDrawing(void);
void ClearDashRows(void);
void CreateDashSoundPlayer(void);
void DrawDashSolidRect(u32 color, f32 x, f32 y, f32 w, f32 h);
void PlayNextSound(void);
char* FormatIntegerWithSuffix(s32 value, char* out);
void DrawFormattedText(f32 scale, u32 color, int flags, f32 x, f32 y, f32 w, const char* fmt, ...);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void DeleteDashSoundPlayer(void);
void DrawArcSegment(u32 color, int segs, s32 tex, f32 x, f32 y, f32 w, f32 h, f32 start, f32 step, f32 u0, f32 v0, f32 u1, f32 v1);
void DrawCenteredText(const char* text);
void DrawCenteredTextWithBackground(const char* text);
void DrawContinueBackground(f32 x, f32 y, f32 scale);
void DrawFormattedColoredText(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...);
void DrawFormattedTextElement(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...);
void DrawPlayerNameBox(const char* text, int player);
void DrawTextWithBackground(int x, int y, const char* text);
void FreeDashHelper(void);
void FreeDashText(void);
f32 GetDashScreenRight(void);
f32 GetDashTextHeight(f32 scale);
f32 GetPlayerViewBoxRight(int player);
void LoadDashFonts(const char* font);
void LoadDashboardAssets(void);
void SetScreenViewports(int n);
void ShowMessageText(const char* text, int);
void UpdateDashSoundVolume(void);
#ifdef __cplusplus
}
#endif

#endif
