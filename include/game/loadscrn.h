#ifndef GAME_LOADSCRN_H
#define GAME_LOADSCRN_H
// loadscrn.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ShowKioskLoadScreen(int track, int eve, int difficulty);
void FinishLoadingScreen(void);
}

#endif
