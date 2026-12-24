#ifndef GAME_TRAIL_H
#define GAME_TRAIL_H
// trail.cpp's functions that other files use, as it defines them.
#include "game/common.h"

void InitializeTerrainTrails(void);
void FreeTerrainTrails(void);
void ResetTerrainTrails(void);
void UpdateTerrainTrails(void);
void DrawTerrainTrails(int);

#endif
