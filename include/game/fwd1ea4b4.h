#ifndef GAME_FWD1EA4B4_H
#define GAME_FWD1EA4B4_H
// Preparing and freeing damage and colour records for the track's full vehicle list.
#include "game/common.h"

void InitCarStateBlocks(const s32* ids, int n);
void FreeCarStateBlocks(void);

#endif
