#ifndef GAME_SPLITSCR_H
#define GAME_SPLITSCR_H
// splitscr.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void LoadCarTexture(void);
void ForgetSplitScreenCarTexture(void);
void DrawSplitScreenOverlay(void);
}

#endif
