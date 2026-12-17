#ifndef GAME_SWLMAP_H
#define GAME_SWLMAP_H
// swlmap.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void LoadSwlMapTexture(void);
void RenderSwlMap(void);
void FreeSwlMap(void);
s32 GetSwlMapTexture(void);
}

#endif
