#ifndef GAME_SWLMAP_H
#define GAME_SWLMAP_H
// swlmap.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

s32 GetSwlMapTexture(void);

void FreeSwlMap(void);
void LoadSwlMapTexture(void);
void RenderSwlMap(void);

#ifdef __cplusplus
}
#endif

#endif
