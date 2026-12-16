#ifndef GAME_MEM_H
#define GAME_MEM_H
// mem.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include "game/log.h"

#ifdef __cplusplus
extern "C" {
#endif

void MemFreeType1(void* p);
void*MemAlloc(const char* name, u32 size);
void SetMemAlignment(s32 align);
void UseMem2ForNextAlloc(void);
void MemAllowWhenDisabled(void);
void MemForbidWhenDisabled(void);
s32 GetHeapUsedBytes(int arena);
int IsMemAllowedWhenDisabled(void);
void ShrinkStackBlock(void* p, u32 amount);

int InitializeMemorySystem(u32 unused);
void* MemAllocPhys(const char* name, u32 size);
void MemFreeType2(void* p);
void ShutdownMemorySystems(void);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
// Global allocation operators defined by mem.cpp; keep C++ linkage and size_t.
void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void* operator new(size_t size);
void operator delete(void* p);
void operator delete[](void* p);

// Temporarily allow allocation and restore the previous permission on scope exit.
struct HeapGuard {
    u8 open;
    HeapGuard() {
        open = IsMemAllowedWhenDisabled();
        if (!open) {
            MemAllowWhenDisabled();
        }
    }
    ~HeapGuard() {
        if (!open) {
            MemForbidWhenDisabled();
        }
    }
};

struct SimpleHeap;

// In front of every allocation of a SimpleHeap. Names are guesses.
struct HeapBlock {
    u32 magic;         // offset 0x0 (0xABCFEED0)
    s32 size;          // offset 0x4
    HeapBlock* next;   // offset 0x8
    SimpleHeap* heap;  // offset 0xC
};

// A best-fit heap in memory that the owner provides (textures, movies). The class name is in the retail strings;
// the names of the members and of every method except Dump and the destructor are guesses.
struct SimpleHeap {
    SimpleHeap(void* mem, s32 size, u32 alignment) {
        used = 0;
        align = alignment - 1;
        HeapBlock* block = (HeapBlock*)mem;
        InitBlock(block, size);
        free = block;
        active = 1;
    }
    ~SimpleHeap(void) {
        if (used) {
            Dump("~SimpleHeap");
            GamePanic("SimpleHeap Destroyed with pending allocations");
        }
    }
    static void ReportAllocationFailure(s32 size) {
        GamePanic("SimpleHeap: out of memory for %d byte allocation.", size);
    }
    s32 RoundUp(s32 size) { return (size + align) & ~align; }
    void* Data(HeapBlock* block) { return (u8*)block + align + 1; }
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
    void UnlinkUsedBlock(HeapBlock* block) {
        HeapBlock* used_block;
        for (HeapBlock** used_link = &used; (used_block = *used_link) != 0; used_link = &used_block->next) {
            if (used_block == block) {
                *used_link = block->next;
                break;
            }
        }
    }
    HeapBlock** ReleaseBlock(void* allocation) {
        HeapBlock* block = (HeapBlock*)((u8*)allocation - (align + 1));
        UnlinkUsedBlock(block);
        block->next = free;
        free = block;
        return &free;
    }
    void CoalesceFreeBlocks(HeapBlock**& block_link) {
        int merged;
        do {
            merged = 0;
            HeapBlock* block;
            HeapBlock* other_block;
            for (HeapBlock** free_link = &free; (other_block = *free_link) != 0; free_link = &other_block->next) {
                block = *block_link;
                int adjacent = 1;
                if ((1 + ((u8*)block + align) + block->size) != (u8*)other_block &&
                    (1 + ((u8*)other_block + align) + other_block->size) != (u8*)block) {
                    adjacent = 0;
                }
                if (adjacent) {
                    HeapBlock** first = block_link;
                    if ((1 + ((u8*)other_block + align) + other_block->size) == (u8*)block) {
                        first = free_link;
                        free_link = block_link;
                    }
                    (*first)->size += (*free_link)->size + ((align + 0x10) & ~align);
                    *free_link = (*free_link)->next;
                    block_link = first;
                    merged = 1;
                    break;
                }
            }
        } while (merged);
    }
    void Free(void* allocation) {
        HeapBlock** block_link = ReleaseBlock(allocation);
        CoalesceFreeBlocks(block_link);
    }

    u8 active;        // offset 0x0
    s32 align;        // offset 0x4 (the alignment - 1)
    HeapBlock* free;  // offset 0x8
    HeapBlock* used;  // offset 0xC
};

#endif

static inline void CopyBytesForward(u8* dst, const u8* src, int n) {
    while (--n >= 0) {
        *dst++ = *src++;
    }
}

#endif
