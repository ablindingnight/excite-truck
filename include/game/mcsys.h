#ifndef GAME_MCSYS_H
#define GAME_MCSYS_H
// mcsys.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void AddMemCardChunk(u32 cookie, u32 version, void* data, s32 size, void (*cb)(int));
void ResetMemCardChunks(void);
void MemCardSystemEndOperation(void);
int MemCardSystemLoad(void);
int MemCardSystemSave(void);
int SaveMemCard(void);
void MemCardSystemPrepare(void);
void OnLoadMemoryCardSystem(int);
}

#endif
