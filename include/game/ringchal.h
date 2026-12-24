#ifndef GAME_RINGCHAL_H
#define GAME_RINGCHAL_H
// ringchal.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class GameMode;
struct RaceSetup;

extern "C" {
GameMode* CreateRingChalMaster(const RaceSetup* race);
void StartRingChalSet(int a, int b, int set);
}

#endif
