// How computer trucks vary speed, steering and catch-up help according to their gap from player 1.
#ifndef GAME_ORBIT_H
#define GAME_ORBIT_H

#include "game/common.h"

struct CarDef;
struct RaceOpts;

void InitializeOrbitParameters(int n, const CarDef* cars, const RaceOpts* race);
int IsOrbitActive(void);
void FreeOrbit(void);
void ResetOrbit(void);
void UpdateOrbitPositions(void);
int GetOrbitSuicide(int i);
f32 GetOrbitSpeedFactor(int i);
f32 GetOrbitWanderBlend(int i, f32* wander);
int GetOrbitPark(int i);
int HasOrbitInfTurbo(int i);
int HasOrbitTree(int i);
int GetOrbitLowGravity(int i);
void CheckTurtleEnabled(f32 left);
int IsBehindOrbitRjDistance(int i);
int GetOrbitTurboTap(void);
int IsAboveOrbitThrottle(f32 throttle);

#endif
