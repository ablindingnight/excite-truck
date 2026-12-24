#ifndef GAME_WATERPOOL_H
#define GAME_WATERPOOL_H
// waterpool.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitWaterPools(void);
void FreeWaterPools(void);
void UpdateWaterPools(void);
void DrawWaterPools(void);
}

#endif
