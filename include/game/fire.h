#ifndef GAME_FIRE_H
#define GAME_FIRE_H
// Fire effects (fire.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void InitFireModule(void);
void InitializeFireSystems(void);
void ReleaseFireResources(void);
void ResetFireEffects(void);
void DrawFireEffects(int);
void UpdateFireEffects(void);
void SpawnBigRing(const ValMatrix* frame, f32 radius);
void SpawnFireAt(const ValVec3* pos);
}

#endif
