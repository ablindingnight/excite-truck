// Memory arenas: the usable MEM1/MEM2 range, start aligned to 128 bytes.
// Main function: GetMemoryArena ("mem: bad memory id %d"). Called from: mem.
#include "game/common.h"
#include "game/memarena.h"
#include "game/ptrint.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/OS/OSArena.h>



// Gives arena id's start, rounded up to 128 bytes, and its size: 0 is MEM1, 1 is MEM2, another id is fatal.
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
