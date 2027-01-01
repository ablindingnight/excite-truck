#ifndef GAME_FIRE_H
#define GAME_FIRE_H
// Wheel flames, exhaust backfires and fire on Gate Challenge posts.
#include "game/common.h"

void InitFireModule(void);
void InitializeFireSystems(void);
void ReleaseFireResources(void);
void ResetFireEffects(void);
void DrawFireEffects(int);
void UpdateFireEffects(void);
void SpawnBigRing(const ValMatrix* frame, f32 radius);  // never reached: nothing sets ObstacleObjDesc flag 2
void SpawnFireAt(const ValVec3* pos);

#endif
