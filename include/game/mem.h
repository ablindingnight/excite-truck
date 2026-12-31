#ifndef GAME_MEM_H
#define GAME_MEM_H
// mem.cpp's functions that other files call, as it defines them.
#include "game/common.h"
#include "game/log.h"

int InitializeMemorySystem(u32 unused);
void ShutdownMemorySystems(void);
void SetMemAlignment(s32 align);
void UseMem2ForNextAlloc(void);
s32 GetHeapUsedBytes(int arena);
void* MemAlloc(const char* name, u32 size);
void* MemAllocPhys(const char* name, u32 size);
void MemFreeType1(void* p);
void MemFreeType2(void* p);
void MemForbidWhenDisabled(void);
void MemAllowWhenDisabled(void);
int IsMemAllowedWhenDisabled(void);
void ShrinkStackBlock(void* p, u32 amount);
void OnWindowOpened(void);

void* operator new[](size_t size, const char* name);
void operator delete(void* p);
void operator delete[](void* p);
// Global allocation operators defined by mem.cpp; keep C++ linkage and size_t.
void* operator new(size_t size, const char* name);
void* operator new(size_t size);

// Temporarily allow allocation and restore the previous permission on scope exit.
struct HeapGuard {
    // Whether memory was already allowed when the guard began; if not, the destructor forbids it again.
    u8 open;
    // Saves the current permission and temporarily allows allocation and freeing while memory is disabled.
    HeapGuard() {
        open = IsMemAllowedWhenDisabled();
        if (!open) {
            MemAllowWhenDisabled();
        }
    }
    // Reinstates the disabled-memory panic for allocation and freeing if this guard turned it off.
    ~HeapGuard() {
        if (!open) {
            MemForbidWhenDisabled();
        }
    }
};

struct SimpleHeap;

// In front of every allocation of a SimpleHeap.
struct HeapBlock {
    u32 magic;         // offset 0x0 (0xABCFEED0)
    // Data bytes after the header (rounded); best fit picks by it, and splits and merges resize it.
    s32 size;          // offset 0x4
    // Next block in the heap's used or free list; 0 at the end.
    HeapBlock* next;   // offset 0x8
    // The SimpleHeap the block belongs to (InitBlock); nothing reads it.
    SimpleHeap* heap;  // offset 0xC
};

// A best-fit heap in memory that the owner provides (textures, movies). The class name is in the game's strings.
struct SimpleHeap {
    // Starts an active heap with no used blocks and one free block in the supplied memory.
    SimpleHeap(void* mem, s32 size, u32 alignment) {
        used = 0;
        align = alignment - 1;
        HeapBlock* block = (HeapBlock*)mem;
        InitBlock(block, size);
        free = block;
        active = 1;
    }
    // If used blocks remain, calls Dump, which produces no output here, then calls GamePanic.
    ~SimpleHeap(void) {
        if (used) {
            Dump("~SimpleHeap");
            GamePanic("SimpleHeap Destroyed with pending allocations");
        }
    }
    // Calls GamePanic with the failed allocation size. The panic reaches Abend without printing the message here.
    static void ReportAllocationFailure(s32 size) {
        GamePanic("SimpleHeap: out of memory for %d byte allocation.", size);
    }
    // Rounds the byte count up to an alignment boundary using align as the low-bit mask.
    s32 RoundUp(s32 size) { return (size + align) & ~align; }
    // A block's data starts one alignment step past the block's own start (align holds the alignment - 1).
    void* Data(HeapBlock* block) { return (u8*)block + align + 1; }
    // Finds the first byte past a block's data so the free list can detect neighbours in either order.
    void* End(HeapBlock* block) { return (u8*)Data(block) + block->size; }
    // Sets the block magic and owner, clears the next link and deducts the rounded header from the size.
    void InitBlock(HeapBlock* block, s32 size) {
        block->magic = 0xABCFEED0;
        block->next = 0;
        block->size = size - RoundUp(sizeof(HeapBlock));
        block->heap = this;
    }
    // Cuts what is left behind n bytes off the block. Returns the new free block, or 0 when too little is left.
    HeapBlock* SplitBlock(HeapBlock* block, s32 n) {
        HeapBlock* split = 0;
        if (block->size - n > RoundUp(sizeof(HeapBlock)) + 0x20) {
            split = (HeapBlock*)((u8*)Data(block) + n);
            InitBlock(split, block->size - n);
            block->size = n;
        }
        return split;
    }
    // Takes the smallest fitting block, splitting it if possible. Failure panics only when the heap is active.
    void* Alloc(s32 size) {
        s32 n = RoundUp(size);
        void* res = 0;
        HeapBlock** best = 0;
        s32 bestSize = 0x7FFFFFFF;
        for (HeapBlock** link = &free; *link; link = &(*link)->next) {
            HeapBlock* block = *link;
            if (block->size >= n && bestSize > block->size) {
                best = link;
                bestSize = block->size;
            }
        }
        if (best) {
            HeapBlock* block = *best;
            HeapBlock* next = block->next;
            HeapBlock* split = SplitBlock(block, n);
            if (split) {
                split->next = next;
                *best = split;
            } else {
                *best = next;
            }
            block->next = used;
            used = block;
            res = Data(block);
        }
        if (!res && active) {
            ReportAllocationFailure(n);
        }
        return res;
    }
    // Sends each used and free block and the KB totals to DebugPrint, which prints nothing in this build.
    void Dump(const char* who) {
        DebugPrint("SimpleHeap dump: %s", who);
        DebugPrint("Allocated:");
        u32 total = 0;
        for (HeapBlock* b = used; b; b = b->next) {
            DebugPrint("\tuser ptr %8.8p: %d", b + 1, b->size);
            total += b->size;
        }
        DebugPrint("\t%dK total", total >> 10);
        u32 nfree = 0;
        DebugPrint("Free:");
        for (HeapBlock* b = free; b; b = b->next) {
            DebugPrint("\tuser ptr %8.8p: %d", b + 1, b->size);
            nfree += b->size;
        }
        DebugPrint("\t%dK total", nfree >> 10);
    }
    // Returns the used block to the free list and repeatedly joins adjacent free blocks on either side.
    void Free(void* p) {
        HeapBlock* block = (HeapBlock*)((u8*)p - (align + 1));  // back from the data to its block (see Data)
        HeapBlock** link;  // one cursor for both loops
        for (link = &used; *link; link = &(*link)->next) {
            if (*link == block) {
                *link = block->next;
                break;
            }
        }
        block->next = free;
        free = block;
        // Joins the block with its neighbours until none is left.
        link = &free;
        int merged;
        do {
            merged = 0;
            HeapBlock* other;
            for (HeapBlock** walk = &free; (other = *walk) != 0; walk = &other->next) {
                int adjacent = 1;
                if (End(*link) != other && End(other) != *link) {
                    adjacent = 0;
                }
                if (adjacent) {
                    HeapBlock** first = link;
                    if (End(other) == *link) {
                        first = walk;
                        walk = link;
                    }
                    (*first)->size += (*walk)->size + RoundUp(sizeof(HeapBlock));
                    *walk = (*walk)->next;
                    link = first;
                    merged = 1;
                    break;
                }
            }
        } while (merged);
    }

    // Normally a failed allocation panics. The mip cache clears this switch so its heap can return null quietly.
    u8 active;        // offset 0x0
    s32 align;        // offset 0x4 (the alignment - 1)
    // Head of the free list (one block over the whole memory at first); Free pushes onto it and merges neighbours.
    HeapBlock* free;  // offset 0x8
    // Head of the used list (new blocks go in front); a heap destroyed with any left panics.
    HeapBlock* used;  // offset 0xC
};

// Copies bytes forward from src to dst, advancing both pointers after each byte.
static inline void CopyBytesForward(u8* dst, const u8* src, int n) {
    while (--n >= 0) {
        *dst++ = *src++;
    }
}

#endif
