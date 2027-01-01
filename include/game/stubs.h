#ifndef GAME_STUBS_H
#define GAME_STUBS_H
// Empty routines for race setup, cleanup, world updates and completed timed laps.
#include "game/common.h"

struct RaceSetup;

void OnWorldSetup(RaceSetup*);
void OnWorldTeardown(RaceSetup*);
void OnDeityCarUpdate(int, f32);
void OnWorldUpdate(void);

#endif
