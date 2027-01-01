// Startup sets aside 16 KiB of working space for drawing track scenery.
// Unused: the scenery file this drawing method needs is missing. The game would save the drawing data
// and restore the same data before drawing each group in priority order.
// Talks to: kernel, mlist.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/scratch.h"


u8 gScratchMemory[0x4000];
const char* gScratchOwner;  // who is using the buffer
u8* gScratchBuffer;

// Points the shared scratch buffer at its 16 KiB array during kernel startup.
void InitScratchBuffer(void) { gScratchBuffer = gScratchMemory; }

// Unused: the empty shutdown routine would leave the buffer in place.
void ScratchEnd(void) {}

// Unused: would remember the drawing step's label without copying the text or checking who already uses the space.
void SetScratchOwner(const char* owner) { gScratchOwner = owner; }

// Unused: would clear the label after saving the drawing data. When drawing each group, the game would
// clear the label after drawing the textured surfaces and before drawing the group's objects.
void ClearScratchOwner(void) { gScratchOwner = 0; }

// Unused: would save all 16 KiB after testing which pieces are visible.
void CopyFromScratchBuffer(void* dst) { memcpy(dst, gScratchBuffer, sizeof(gScratchMemory)); }

// Unused: would restore all 16 KiB before drawing a priority group.
void CopyToScratchBuffer(const void* src) { memcpy(gScratchBuffer, src, sizeof(gScratchMemory)); }
