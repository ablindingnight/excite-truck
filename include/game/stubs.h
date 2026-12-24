#ifndef GAME_STUBS_H
#define GAME_STUBS_H
// stubs.cpp's functions that other files use, as it defines them.
#include "game/common.h"

struct RaceSetup;

extern "C" {
void OnWorldSetup(RaceSetup*);
void OnWorldTeardown(RaceSetup*);
void OnDeityCarUpdate(int, f32);
void OnWorldUpdate(void);
}

#endif
