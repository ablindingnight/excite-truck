#ifndef GAME_POOL_H
#define GAME_POOL_H
// Fixed amounts of reusable memory for objects of the same size.
#include "game/common.h"

// Each pool serves one kind of object. Menu screens and drawing lists use separate pools.
class Pool {
public:
    Pool(const char* name, s32 count, s32 size);
    virtual ~Pool(void);

    void Init(const char* tag, s32 block_count, s32 size, void* buffer);
    void Reset(void);
    void* Alloc(void);
    void Free(void* block);
    s32 ElemSize() const { return elemSize; }

    // The game always stops if a request finds no free block.
    u8 panic;          // offset 0x4
    // Unused: would mark memory supplied from outside the pool. The game always reserves new memory.
    u8 external;       // offset 0x5
    // The name given to the pool at setup. The game uses the name both when reserving memory
    // and when stopping because no blocks are free.
    const char* name;  // offset 0x8
    // Start of the memory reserved for all the blocks.
    u8* mem;           // offset 0xC
    // First free block, if any. Each free block leads to the next.
    void** free;       // offset 0x10
    // Size of one block in bytes.
    s32 elemSize;      // offset 0x14
    // Number of blocks reserved when the pool was created.
    s32 count;         // offset 0x18
    // Number of blocks in use. The game finds available space by checking for a free block.
    s32 used;          // offset 0x1C
};

#endif
