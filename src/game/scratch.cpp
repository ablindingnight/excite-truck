// 16K scratch buffer (0x801293B4-0x80129400): a shared save/restore area. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void* memcpy(void* dst, const void* src, size_t n);
}

u8 gScratchMemory[0x4000];
s32 gScratchOwner;
u8* gScratchBuffer;

extern "C" {

void InitScratchBuffer(void) { gScratchBuffer = gScratchMemory; }

void fn_801293C4(void) {}

void SetScratchOwner(s32 owner) { gScratchOwner = owner; }

void ClearScratchOwner(void) { gScratchOwner = 0; }

void CopyFromScratchBuffer(void* dst) { memcpy(dst, gScratchBuffer, 0x4000); }

void CopyToScratchBuffer(const void* src) { memcpy(gScratchBuffer, src, 0x4000); }

}  // extern "C"
