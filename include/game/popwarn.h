#ifndef GAME_POPWARN_H
#define GAME_POPWARN_H
// popwarn.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int IsCareerModeActive(void);
void MenuDoDemo(void);
void HandleKioskAttractLoop(void);
}

#endif
