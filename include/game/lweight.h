#ifndef GAME_LWEIGHT_H
#define GAME_LWEIGHT_H
// Ground material maps. Drawing uses texture handles, water checks use weights at ground cell coordinates.
// Unused: SaveMaterialMapTgas belongs to the terrain editor.
#include "game/common.h"

u32 GetLayerWeight(short x, short z, int layer);
s32 GetWeightTexture(int i);
void LoadLayerWeightMaps(void);
void ReleaseLayerWeightTextures(void);
void SaveMaterialMapTgas(void);

#endif
