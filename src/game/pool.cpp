// Fixed-size object pool (0x8012A13C-0x8012A388): a free list carved from one MemAlloc block (or a
// caller-supplied buffer). Names are guesses.
// Main type: Pool (Init, Reset, Alloc, Free; "Panic: out of memory in pool(%s)"). Talks to: mem.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/pool.h"

extern "C" {
void* MemAllocType1(const char* name, u32 size);  // MemAlloc
void MemFreeType1(void* p);                      // MemFree
void GamePanic(const char* fmt, ...);         // fatal: print, then exit() -> PPCHalt (never returns)
}


Pool::Pool(const char* name, s32 count, s32 size) { Init(name, count, size, 0); }

void Pool::Init(const char* n, s32 c, s32 size, void* buffer) {
    external = buffer != 0;
    panic = 1;
    elemSize = size;
    count = c;
    name = n;
    if (!buffer) {
        mem = (u8*)MemAllocType1(n, c * size);
    } else {
        mem = (u8*)buffer;
    }
    if (mem) {
        free = (void**)mem;
        Reset();
    } else {
        GamePanic("Unable to allocate memory for pool");
    }
}

void Pool::Reset(void) {
    u8* end = (u8*)free + (count - 1) * elemSize;
    for (u8* q = (u8*)free; q < end; q += ElemSize()) {
        *(void**)q = q + ElemSize();
    }
    *(void**)end = 0;
    used = 0;
}

Pool::~Pool(void) {
    if (!external) {
        MemFreeType1(mem);
    }
    mem = 0;
}

void* Pool::Alloc(void) {
    void** p = free;
    if (!p) {
        if (panic) {
            GamePanic("Panic: out of memory in pool(%s)", name);
        } else {
            return 0;
        }
    }
    if (free) {
        free = (void**)*free;
    }
    used++;
    return p;
}

void Pool::Free(void* p) {
    *(void**)p = free;
    free = (void**)p;
    used--;
}
