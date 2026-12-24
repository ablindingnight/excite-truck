#ifndef GAME_FWD1EA4B4_H
#define GAME_FWD1EA4B4_H
// Car state block forwarders (fwd1ea4b4.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void InitCarStateBlocks(const s32* ids, int n);
void FreeCarStateBlocks(void);
}

#endif
