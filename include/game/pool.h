#ifndef GAME_POOL_H
#define GAME_POOL_H
// Fixed-size block pool allocator (pool.cpp; used by joint, mrender, res, sound, uictx, voicesnd).
#include "game/common.h"

// Fixed-size block allocator backed by its own or a supplied buffer.
// Draw list wrappers and UI contexts use separate pools.
class Pool {
public:
    Pool(const char* name, s32 count, s32 size);
    virtual ~Pool(void);

    void Init(const char* tag, s32 block_count, s32 size, void* buffer);
    void Reset(void);
    void* Alloc(void);
    void Free(void* block);
    s32 ElemSize() const { return elemSize; }

    // Always enabled. Exhausting the free list calls GamePanic and never takes the optional null return.
    u8 panic;          // offset 0x4
    // Always false. The sole constructor passes a null buffer, so destruction frees the pool's own allocation.
    u8 external;       // offset 0x5
    // Borrowed allocation tag identifies an exhausted pool. Failure to allocate the pool uses a fixed message.
    const char* name;  // offset 0x8
    // Base of the block storage. The free list starts here and the destructor frees only storage allocated by the pool.
    u8* mem;           // offset 0xC
    // Head of the free-block list (each free block's first word links the next); 0 when every block is taken.
    void** free;       // offset 0x10
    // Byte stride between free blocks. Reset links each block to the next and terminates the last with null.
    s32 elemSize;      // offset 0x14
    // Reset links blocks one element apart and writes a null link in the last block, at index count minus one.
    s32 count;         // offset 0x18
    // Outstanding block count since Reset. Only the free list determines whether an allocation can succeed.
    s32 used;          // offset 0x1C
};

#endif
