#ifndef GAME_ROMFONT_H
#define GAME_ROMFONT_H
// romfont.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void DisplayMessageCentered(const char* msg);
void InitializeRomFont(void);
void FreeRomFont(void);
void RenderLoadingScreen(void);
}

#endif
