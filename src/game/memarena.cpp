// At startup the game uses the Wii's available memory ranges to set up separate heaps in MEM1 and MEM2.
// For each heap the game rounds the start up to a 128-byte boundary and leaves the upper limit alone.
// Subtracting the aligned start from the upper limit gives the number of bytes available.
// Talks to: mem, log.
#include "game/common.h"
#include "game/memarena.h"
#include "game/ptrint.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/OS/OSArena.h>



// Reports the start and size for MEM1 on request 0 and MEM2 on request 1.
// Unused: any other request would stop the game.
void GetMemoryArena(int id, void** start, u32* size) {
    UPtrInt hi = 0;
    UPtrInt lo = 0;
    if (id == 0) {
        lo = (UPtrInt)OSGetMEM1ArenaLo();
        hi = (UPtrInt)OSGetMEM1ArenaHi();
    } else if (id == 1) {
        lo = (UPtrInt)OSGetMEM2ArenaLo();
        hi = (UPtrInt)OSGetMEM2ArenaHi();
    } else {
        GamePanic("mem: bad memory id %d", id);
    }
    lo = (lo + 0x7F) & ~0x7F;
    *start = (void*)lo;
    *size = hi - lo;
}
