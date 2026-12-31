// 16K scratch buffer: a shared save/restore area. Called by: kernel, mlist.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/scratch.h"


u8 gScratchMemory[0x4000];
const char* gScratchOwner;  // who is using the buffer
u8* gScratchBuffer;

// Points the shared scratch buffer at its 16 KiB array during kernel startup.
void InitScratchBuffer(void) { gScratchBuffer = gScratchMemory; }

// Empty shutdown hook. The scratch buffer still points at the static array.
void ScratchEnd(void) {}

// Unused track.grf path. Stores the calculation or flush label without copying it or checking ownership.
void SetScratchOwner(const char* owner) { gScratchOwner = owner; }

// Unused track.grf path. Clears the owner label after saving the render data or finishing the batches.
void ClearScratchOwner(void) { gScratchOwner = 0; }

// Unused track.grf path. Saves all 16 KiB of scratch data for the later render queue flushes.
void CopyFromScratchBuffer(void* dst) { memcpy(dst, gScratchBuffer, sizeof(gScratchMemory)); }

// Unused track.grf path. Restores the saved 16 KiB before flushing a render priority.
void CopyToScratchBuffer(const void* src) { memcpy(gScratchBuffer, src, sizeof(gScratchMemory)); }
