#ifndef GAME_MROLL_H
#define GAME_MROLL_H
// mroll.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int GetRollCallPlayerCount(void);
void ResetRollCall(void);
void GetRollCallPlayer(int id, u32* car, u32* color, s32* slot);
int AreFirstTwoControllersConnected(void);
}

#endif
