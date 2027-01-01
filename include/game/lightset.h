#ifndef GAME_LIGHTSET_H
#define GAME_LIGHTSET_H
// Resets the tyre records that the game writes but never reads.
#include "game/common.h"

void ResetAllPlayerTires(void);
void LightSetEnd(void);  // empty in the shipped game
void ResetPlayerTires(int i);

#endif
