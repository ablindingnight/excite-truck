#ifndef GAME_RECSCREEN_H
#define GAME_RECSCREEN_H
// recscreen.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ShowEventRecordsMenu(int event, int difficulty);
void HandleRecordsMenu(void);
}

#endif
