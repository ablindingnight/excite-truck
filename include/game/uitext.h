#ifndef GAME_UITEXT_H
#define GAME_UITEXT_H
// uitext.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void LoadUiFont(void);
void FreeUIText(void);
void BeginUIText(void);
void EndUITextDraw(void);
int GetUITextHeight(void);
void DrawUIText(int x, int y, const char* text, u32 color);
void DrawUITextF(int x, int y, u32 color, const char* fmt, ...);
void DrawUIRect(int x0, int y0, int x1, int y1, u32 color);
}

#endif
