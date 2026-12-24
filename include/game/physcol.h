#ifndef GAME_PHYSCOL_H
#define GAME_PHYSCOL_H
// physcol.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class CollVolume;
struct SolGroup;

extern "C" {
void CollidePhobs(CollVolume** list, int n);
void LoadTrackSolution(void);
void StartTrackCollision(void);
void ReleaseSolGroups(void);
void SetGameSolGroup(SolGroup* group);
void EnableTrackCollision(void);
}

#endif
