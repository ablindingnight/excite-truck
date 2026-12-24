#ifndef GAME_BOOSTMAN_H
#define GAME_BOOSTMAN_H
// Boost areas (boostman.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void CreateBoostManager(void);
int IsCarInBoostArea(int car);
void DrawBoostAreas(void);
void ClearBoostManager(void);
}

#endif
