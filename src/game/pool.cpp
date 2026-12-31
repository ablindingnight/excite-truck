// Fixed-size object pool: a free list carved from one MemAlloc block (or a
// caller-supplied buffer).
// Main type: Pool (Init, Reset, Alloc, Free; "Panic: out of memory in pool(%s)"). Talks to: mem.
#include "game/common.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/pool.h"



// Allocates the pool's own block storage and initializes its free list.
Pool::Pool(const char* name, s32 count, s32 size) { Init(name, count, size, 0); }

// Takes block_count blocks of size bytes from the buffer given, or from a new allocation, and links them into the
// free list; no memory is a fatal error. A full pool is a fatal error unless panic is cleared.
void Pool::Init(const char* tag, s32 block_count, s32 size, void* buffer) {
    external = buffer != 0;
    panic = 1;
    elemSize = size;
    count = block_count;
    name = tag;
    if (!buffer) {
        mem = (u8*)MemAlloc(tag, block_count * size);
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

// Links all count blocks, starting at the free pointer, into one free list (each block's first word points at the
// next) and sets the used count to 0.
void Pool::Reset(void) {
    u8* end = (u8*)free + (count - 1) * ElemSize();
    for (u8* q = (u8*)free; q < end; q += ElemSize()) {
        *(void**)q = q + ElemSize();
    }
    *(void**)end = 0;
    used = 0;
}

// Gives back the memory unless the buffer came from the caller.
Pool::~Pool(void) {
    if (!external) {
        MemFreeType1(mem);
    }
    mem = 0;
}

// Takes the first free block; with none left it is a fatal error, or 0 when panic is cleared.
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

// Puts the block back at the front of the free list.
void Pool::Free(void* block) {
    *(void**)block = free;
    free = (void**)block;
    used--;
}
