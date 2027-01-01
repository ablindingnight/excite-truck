#ifndef GAME_SMOKE_H
#define GAME_SMOKE_H
// Truck smoke setup and reset, fire puff requests and the empty explosion hook. Car updates run via efxman.
#include "game/common.h"

void InitializeSmokeSystems(void);
void CleanUpSmokeEffects(void);
void ResetSmoke(void);
void DrawSmoke(int mode);
void UpdateSmoke(void);
void SpawnLargeFireSmoke(const ValVec3* position, const ValVec3* velocity);
void SpawnSmallFireSmoke(const ValVec3* position, const ValVec3* velocity);
void SpawnExplosionSmoke(const void*, const ValVec3*, f32);

#endif
