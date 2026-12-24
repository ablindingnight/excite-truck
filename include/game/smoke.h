#ifndef GAME_SMOKE_H
#define GAME_SMOKE_H
// smoke.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeSmokeSystems(void);
void CleanUpSmokeEffects(void);
void ResetSmoke(void);
void DrawSmoke(int mode);
void UpdateSmoke(void);
void SpawnLargeFireSmoke(const ValVec3* position, const ValVec3* velocity);
void SpawnSmallFireSmoke(const ValVec3* position, const ValVec3* velocity);
void SpawnExplosionSmoke(const void*, const ValVec3*, f32);
}

#endif
