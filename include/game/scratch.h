#ifndef GAME_SCRATCH_H
#define GAME_SCRATCH_H
// scratch.cpp's functions and data that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitScratchBuffer(void);
void ScratchEnd(void);
void SetScratchOwner(const char* owner);
void ClearScratchOwner(void);
void CopyFromScratchBuffer(void* dst);
void CopyToScratchBuffer(const void* src);
}

extern u8* gScratchBuffer;

#endif
