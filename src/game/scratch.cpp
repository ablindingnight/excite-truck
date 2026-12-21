// 16K scratch buffer (0x801293B4-0x80129400): a shared save/restore area. Names are guesses.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"


u8 gScratchMemory[0x4000];
const char* gScratchOwner;  // who is using the buffer
u8* gScratchBuffer;

extern "C" {

void InitScratchBuffer(void) { gScratchBuffer = gScratchMemory; }

void ScratchEnd(void) {}

void SetScratchOwner(const char* owner) { gScratchOwner = owner; }

void ClearScratchOwner(void) { gScratchOwner = 0; }

void CopyFromScratchBuffer(void* dst) { memcpy(dst, gScratchBuffer, sizeof(gScratchMemory)); }

void CopyToScratchBuffer(const void* src) { memcpy(gScratchBuffer, src, sizeof(gScratchMemory)); }

}  // extern "C"
