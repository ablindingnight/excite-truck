#ifndef GAME_UNK_801BD620_H
#define GAME_UNK_801BD620_H
// unk_801BD620.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void IntegrateCarDynamics(void* solverData, s16 bodyRowStart, s16 contactRowStart, s16 wheelParamRowStart);
}

#endif
