#ifndef GAME_RINGCHAL_H
#define GAME_RINGCHAL_H
// ringchal.cpp's functions that other files call, as it defines them.
#include "game/common.h"

class GameMode;
struct RaceSetup;

GameMode* CreateRingChalMaster(const RaceSetup* race);
// Unused: its one caller, tutorial.cpp's FreestyleChallenge, is made only for a tutorial challenge of type
// "freestyle", and chal_eves.val has only "stunt" ones. (The events' event_type = freestyle is another key.)
void StartRingChalSet(int a, int b, int set);

#endif
