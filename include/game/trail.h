#ifndef GAME_TRAIL_H
#define GAME_TRAIL_H
// Tire dust and grass, collision puffs and the separate moving clouds of large dust.
#include "game/common.h"

void InitializeTerrainTrails(void);
void FreeTerrainTrails(void);
void ResetTerrainTrails(void);
void UpdateTerrainTrails(void);
void DrawTerrainTrails(int);

#endif
