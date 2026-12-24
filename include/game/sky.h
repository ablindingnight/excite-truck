#ifndef GAME_SKY_H
#define GAME_SKY_H
// sky.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitSky(void);
void SkyUnload(void);
void SkyDraw(void);
void SetSkyOrDefault(s32 inst);
}

#endif
