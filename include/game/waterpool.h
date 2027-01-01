#ifndef GAME_WATERPOOL_H
#define GAME_WATERPOOL_H
// Set up and release wheel spray. No course supplies the optional pools to update or draw.
#include "game/common.h"

void InitWaterPools(void);
void FreeWaterPools(void);
void UpdateWaterPools(void);
void DrawWaterPools(void);

#endif
