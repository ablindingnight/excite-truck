#ifndef GAME_NAMEENT_H
#define GAME_NAMEENT_H
// nameent.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int RunNameEntryMenu(char* name, int maxLen);
void EditDefaultPlayerName(int slot);
}

#endif
