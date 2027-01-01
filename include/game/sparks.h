#ifndef GAME_SPARKS_H
#define GAME_SPARKS_H
// Impact sparks, glass and debris. Chunks draw with world objects, separately from streaks and shards.
#include "game/common.h"

void InitializeSparkEffects(void);
void FreeSparkEffects(void);
void ResetSparkSystems(void);
void UpdateSparkSystems(void);
void DrawSparkEffects(int);
void DrawAllSystems(void);

#endif
