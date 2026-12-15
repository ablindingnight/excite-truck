#ifndef GAME_GMAT_H
#define GAME_GMAT_H
#include "game/common.h"

struct GMat;

extern "C" {
GMat* FindGMatByName(const char* name);
s32 GetGMatLayerSurface(GMat* material, int layer, int offroad);
}

#endif
