#ifndef GAME_CREDITS_H
#define GAME_CREDITS_H
// credits.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ShowCredits(int before, int allowSkip, int after);
}

#endif
