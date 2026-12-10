#ifndef GAME_IDENT_H
#define GAME_IDENT_H
// ident.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

int IdentGetCurrentSlot(void);
const char*IdentGetSlotName(int slot);
char*IdentGetDefaultName(int slot);
void IdentSelectSlot(int slot);

#endif
