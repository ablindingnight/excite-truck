#ifndef GAME_UITEXT_H
#define GAME_UITEXT_H
// uitext.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void BeginUIText(void);
void DrawUIRect(int x0, int y0, int x1, int y1, u32 color);
void EndUITextDraw(void);
void DrawUIText(int x, int y, const char* text, u32 color);

void DrawUITextF(int x, int y, u32 color, const char* fmt, ...);
void FreeUIText(void);
int GetUITextHeight(void);
void LoadUiFont(void);

#ifdef __cplusplus
}
#endif

#endif
