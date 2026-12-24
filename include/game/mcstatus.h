#ifndef GAME_MCSTATUS_H
#define GAME_MCSTATUS_H
// mcstatus.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InstallMemCardDialogs(void);
void RemoveMemCardDialogs(void);
}

#endif
