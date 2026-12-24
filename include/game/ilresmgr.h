#ifndef GAME_ILRESMGR_H
#define GAME_ILRESMGR_H
// ilresmgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void LoadRacingLines(void);
void FreeRacingLines(void);
}

#endif
