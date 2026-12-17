#ifndef GAME_MCSYS_H
#define GAME_MCSYS_H
// mcsys.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ResetMemCardChunks(void);
void MemCardSystemEndOperation(void);
int MemCardSystemLoad(void);
int MemCardSystemSave(void);
int SaveMemCard(void);
void fn_802E712C(void);
}

#endif
