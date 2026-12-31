#ifndef GAME_AIOBST_H
#define GAME_AIOBST_H
// AI obstacles (aiobst.cpp): building and freeing the list; the search, FindAIObstacleGap, is declared in aicar.h.
#include "game/common.h"

struct SolGroup;

void AiObstaclesBeginRace(void);
void FreeAiObstacles(void);
void InitAiObstacles(SolGroup** groups, int n);

#endif
