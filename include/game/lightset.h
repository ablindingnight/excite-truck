#ifndef GAME_LIGHTSET_H
#define GAME_LIGHTSET_H
// Player tire defaults and empty LightSetEnd hook (lightset.cpp).
#include "game/common.h"

void ResetAllPlayerTires(void);
void LightSetEnd(void);  // empty in the shipped game
void ResetPlayerTires(int i);

#endif
