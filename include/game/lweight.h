#ifndef GAME_LWEIGHT_H
#define GAME_LWEIGHT_H
// lweight.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
u32 GetLayerWeight(short x, short z, int layer);
s32 GetWeightTexture(int i);
void LoadLayerWeightMaps(void);
void ReleaseLayerWeightTextures(void);
void SaveMaterialMapTgas(void);
}

#endif
