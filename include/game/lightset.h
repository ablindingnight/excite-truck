#ifndef GAME_LIGHTSET_H
#define GAME_LIGHTSET_H
// lightset.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ResetAllPlayerTires(void);
void LightSetEnd(void);
void ResetPlayerTires(int i);
}

#endif
