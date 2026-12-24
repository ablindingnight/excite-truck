#ifndef GAME_SPARKS_H
#define GAME_SPARKS_H
// sparks.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeSparkEffects(void);
void FreeSparkEffects(void);
void ResetSparkSystems(void);
void UpdateSparkSystems(void);
void DrawSparkEffects(int);
void DrawAllSystems(void);
}

#endif
