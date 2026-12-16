#ifndef GAME_CARRIVAL_H
#define GAME_CARRIVAL_H
// carrival.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int AreRivalsEnabled(void);

void AssignRivalCars(void);

#ifdef __cplusplus
}
#endif

#endif
