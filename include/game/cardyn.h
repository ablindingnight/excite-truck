#ifndef GAME_CARDYN_H
#define GAME_CARDYN_H
// cardyn.cpp's functions that other files use, as it defines them.
#include "game/common.h"

void IntegrateCarDynamics(void* solverData, s16 bodyRowStart, s16 contactRowStart, s16 wheelParamRowStart);

#endif
