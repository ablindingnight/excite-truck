#ifndef GAME_CARRIVAL_H
#define GAME_CARRIVAL_H
// carrival.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int AreRivalsEnabled(void);
void AssignRivalCars(void);
}

extern u8 gInterludeOption;

#endif
