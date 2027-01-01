#ifndef GAME_ROMFONT_H
#define GAME_ROMFONT_H
// gx.cpp loads the ROM font, draws LOADING and frees the font at shutdown. discerr.cpp draws drive messages.
#include "game/common.h"

void DisplayMessageCentered(const char* msg);
void InitializeRomFont(void);
void FreeRomFont(void);
void RenderLoadingScreen(void);

#endif
