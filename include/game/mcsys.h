#ifndef GAME_MCSYS_H
#define GAME_MCSYS_H
// Shared save chunks. Load returns zero either way. Save returns whether the background task accepted the data.
#include "game/common.h"

void AddMemCardChunk(u32 cookie, u32 version, void* data, s32 size, void (*cb)(int));
void ResetMemCardChunks(void);
void MemCardSystemEndOperation(void);
int MemCardSystemLoad(void);
int MemCardSystemSave(void);
int SaveMemCard(void);
void MemCardSystemPrepare(void);
void OnLoadMemoryCardSystem(int);

#endif
