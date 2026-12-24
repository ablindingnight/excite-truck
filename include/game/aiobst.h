#ifndef GAME_AIOBST_H
#define GAME_AIOBST_H
// AI obstacles (aiobst.cpp): its functions, as it defines them.
#include "game/common.h"

struct SolGroup;

extern "C" {
void AiObstaclesBeginRace(void);
void FreeAiObstacles(void);
void InitAiObstacles(SolGroup** groups, int n);
}

#endif
