// Reserves reusable memory for sounds, menus, model joints, background loading and drawing.
// Each pool divides one allocation into a fixed number of equal blocks. A request takes the first free
// block. Returning a block puts it first in line for the next request from that pool.
// The game stops if it cannot reserve the memory or if a request finds no free block.
// Destroying a pool releases all its memory at once.
// Talks to: mem, joint, mrender, res, sound, uictx, voicesnd.
#include "game/common.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/pool.h"



// Allocates the pool's own block storage and initializes its free list.
Pool::Pool(const char* name, s32 count, s32 size) { Init(name, count, size, 0); }

// Reserves enough space for all the blocks and starts with every block free.
// The game always asks for new memory. If there is too little, the game stops during that request.
// Unused: a supplied buffer would let the pool borrow memory instead.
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

// At setup, writes the address of the next block in the first word of each block, in order. The last block
// starts with zero to end the list. The number of blocks in use starts at zero.
void Pool::Reset(void) {
    u8* end = (u8*)free + (count - 1) * ElemSize();
    for (u8* q = (u8*)free; q < end; q += ElemSize()) {
        *(void**)q = q + ElemSize();
    }
    *(void**)end = 0;
    used = 0;
}

// Releases the whole allocation.
// Unused: a pool using borrowed memory would leave that memory alone.
Pool::~Pool(void) {
    if (!external) {
        MemFreeType1(mem);
    }
    mem = 0;
}

// Takes the first free block. A request when the pool is full stops the game.
// Unused: disabling that check would let a request fail without stopping the game or giving out a block.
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
