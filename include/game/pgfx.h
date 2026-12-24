#ifndef GAME_PGFX_H
#define GAME_PGFX_H
// pgfx.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InstallPgfxHandler(void);
void UninstallPgfxHandler(void);
}

#endif
