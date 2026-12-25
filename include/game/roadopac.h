#ifndef GAME_ROADOPAC_H
#define GAME_ROADOPAC_H
// roadopac.cpp's functions that other files call, as it defines them.
#include "game/common.h"

void LoadRoadOpacityTexture(void);
void FreeRoadOpacity(void);
void SaveRoadOpacityTga(void);
void SetRoadOpacityPixel(int x, int z, u32 opacity);
s32 GetRoadOpacityTexture(void);

#endif
