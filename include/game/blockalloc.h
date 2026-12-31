#ifndef GAME_BLOCKALLOC_H
#define GAME_BLOCKALLOC_H
// Lists that grow by fixed blocks taken from a common pool, refilled every frame or track (xlobj, objplace).
// "buffer_list[]" is the game's tag for the pool's storage.
#include "game/simplearray.h"
#include "game/safedelete.h"

// BlockList links these groups of consecutive slots supplied by BlockAllocator.
template <class T>
struct Block : SimpleArray<T> {
    // Starts an empty block on the supplied buffer with room for n elements.
    void Init(T* d, int n) {
        this->data = d;
        this->cap = n;
        this->count = 0;
    }
    // Empties the block and clears its next link while keeping its buffer and capacity.
    void Reset(void) {
        this->count = 0;
        next = 0;
    }
    // The next n elements.
    T* Take(int n = 1) {
        T* p = &this->data[this->count];
        this->count += n;
        return p;
    }
    // Next block in the list. Append links the old tail to the new block and clears the new tail's link.
    Block* next;  // offset 0xC
};

// N elements per block.
template <class T, int N>
struct BlockAllocator {
    // Divides one buffer into N elements per block, then resets the count so all blocks are available.
    BlockAllocator(int n) : blocks(n) {
        buffer = new ("buffer_list[]") T[blocks.cap * N];
        for (int i = 0; i < blocks.cap; i++) {
            blocks.Add()->Init(&buffer[i * N], N);
        }
        blocks.count = 0;
    }
    // Deletes the shared element buffer if present. The blocks array releases its own storage afterward.
    ~BlockAllocator(void) { SafeDeleteArray(buffer); }
    // Takes and resets the next block when the pool has room, or returns null when full.
    Block<T>* Alloc(void) {
        Block<T>* block = 0;
        if (blocks.HasRoom()) {
            block = blocks.Add();
            block->Reset();
        }
        return block;
    }

    // One cap x N element buffer ("buffer_list[]"): the constructor slices it into the blocks, the destructor frees it.
    T* buffer;                            // offset 0x0
    // Pool of blocks over consecutive N-element slices. Clearing the count lets Alloc reuse the slices in order.
    DynamicSimpleArray<Block<T> > blocks;  // offset 0x4
};

// List of blocks used by ObjList, Cell and Item. Add uses the tail or requests a new block
// and returns null if allocation fails.
template <class T, int N>
struct BlockList {
    // Drops both ends of the list without freeing blocks or resetting their counts.
    void Clear(void) { head = tail = 0; }
    // Links the block after the tail, or makes it the first block, then clears the new tail's next link.
    void Append(Block<T>* block) {
        if (!head) {
            head = block;
        }
        if (tail) {
            tail->next = block;
        }
        tail = block;
        block->next = 0;
    }
    // The next free element, or 0 when the pool is used up.
    T* Add(BlockAllocator<T, N>* pool) {
        T* slot = 0;
        if (tail == 0 || !tail->HasRoom()) {
            Block<T>* block = pool->Alloc();
            if (block) {
                Append(block);
                slot = tail->Take();
            }
        } else {
            slot = tail->Take();
        }
        return slot;
    }

    // First block, 0 when the list is empty; Append sets it, and readers walk the blocks from it by next.
    Block<T>* head;  // offset 0x0
    // Add takes space from the last block or links a new one when the list is empty or that block is full.
    Block<T>* tail;  // offset 0x4
};

#endif
