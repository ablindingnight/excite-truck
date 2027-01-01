#ifndef GAME_PHYSCOL_H
#define GAME_PHYSCOL_H
// Body pairs and static solids. See physcol.cpp for the tick order and the ray queries made through phystask.
#include "game/common.h"

class CollVolume;
struct SolGroup;

// UpdatePhysicsTick supplies the active rigid bodies, including during replay simulation.
void CollidePhobs(CollVolume** list, int n);
void LoadTrackSolution(void);
void StartTrackCollision(void);
void ReleaseSolGroups(void);
void SetGameSolGroup(SolGroup* group);
// ResetRacePhysics re-enables the solids in both groups before resetting the bodies.
void EnableTrackCollision(void);

#endif
