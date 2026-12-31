// Rings (ring.cpp, its top comment): loading, switching sets on and off by name, hit and pass counts, drawing.
#ifndef GAME_RING_H
#define GAME_RING_H

#include "game/common.h"

void InitRings(void);
void ResetRingSystem(void);
int ActivateRingSetByName(const char* name);
void FindAndDisableRingSet(const char* name);
int CountPlayerRingEffects(int player);
void UpdateRingSet(void);
void ShutdownRings(void);
V2 FindRingPosition(const char* name, int radius);
int CountRingsPassedByPlayer(const char* name, int player);
int CountRingsNamed(const char* name);

#endif
