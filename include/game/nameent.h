#ifndef GAME_NAMEENT_H
#define GAME_NAMEENT_H
// The profile screen opens the keyboard for an empty profile.
// Unused: a separate editor would change the default player name.
#include "game/common.h"

int RunNameEntryMenu(char* name, int maxLen);
void EditDefaultPlayerName(int slot);

#endif
