// The game's memory allocator, behind MemAlloc, new and delete: two stack heaps, one per Wii memory arena.
// The kernel sets them up at startup.
// MemAlloc, MemAllocPhys and named new all start with MEM1. UseMem2ForNextAlloc selects MEM2
// for one allocation if that arena has space assigned to it. SetMemAlignment also applies once.
// The selected heap can insert padding for alignment above 64 bytes. It rounds the requested size
// up to a multiple of 64 and adds a header with the name, allocation kind and link to the last block.
// Reaching or passing the arena end is fatal. The allocator does not try the other heap.
// Free checks the kind, both header markers, the end marker and any padding up to that marker.
// A mismatch or a second free is fatal. A freed block below a live one still counts as used.
// The heap reclaims consecutive freed blocks from the top. It never fills holes farther down.
// Retry, Restart and replay keep both heaps. Kernel shutdown would require both to be empty,
// but the normal front-end loop never returns to that shutdown.
// Unused: the LightStack allocator and the stripped MemVerifyAll helper. The startup debug marker does nothing.
// Talks to: kernel, memarena, prof, gameloop, res, gx, texture, spu.
#include "game/prof.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/memarena.h"
#include "game/ptrint.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mathutil.h"

#define STACK_COOKIE 'STKA'  // 'STKA'
#define FILL_BYTE 0xE3

// The light stack's block marks.
static const u32 kLightStackHeadMark = 0xAAAA5555;   // in front of each block
static const u32 kLightStackTailMark = 0xFEEDFACE;   // behind each block
static const u32 kLightStackFreedMark = 0x06630216;  // written over the head mark of a freed block

// The 0x10 bytes in front of a light stack block's data, and the 0x10 behind it.
struct LightStackHead {
    // Unused: no LightStack is made. kLightStackHeadMark, or kLightStackFreedMark once freed.
    u32 mark;      // offset 0x0
    // The allocation type; never read.
    s32 type;      // offset 0x4
    u8 pad8[0x8];
};
struct LightStackTail {
    // Unused: no LightStack is made. kLightStackTailMark; never checked.
    u32 mark;      // offset 0x0
    u32 size;      // offset 0x4: the data size, rounded up to 16
    u8 pad8[0x8];
};

// cookie and cookie2 are STACK_COOKIE; Free panics if either has changed.
struct StackBlock {
    u32 cookie;          // offset 0x0
    // Given to Alloc, for panics and Dump.
    char name[0x20];     // offset 0x4
    // 0 once freed; the heap only shrinks when the top block is freed.
    u8 inUse;            // offset 0x24
    u32 size;            // offset 0x28: the data size, rounded up to 64
    u32 request;         // offset 0x2C: the size asked for; the footer cookie is at its 4-byte alignment
    // Allocation type; Free panics if given a different one.
    s32 type;            // offset 0x30
    // The block below, so freed blocks on top can be popped.
    StackBlock* prev;    // offset 0x34
    u8 pad38[0x4];
    u32 cookie2;  // offset 0x3C
    u8 data[];    // offset 0x40
};

namespace {

class Allocator {
public:
    // Empty allocator base constructor. The two StackHeap objects receive their arena bounds later in Init.
    Allocator(void) {}
    virtual void Init(void* base, u32 size) = 0;                   // 0x8
    virtual void Shutdown(void) = 0;                               // 0xC
    virtual void* Alloc(s32 size, const char* name, int type) = 0; // 0x10
    virtual void Free(void* p, int type) = 0;                      // 0x14
    virtual void* Avail(u32 size) = 0;                             // 0x18
    virtual int Contains(void* p) = 0;                             // 0x1C
    virtual u32 GetUsed(void) = 0;                                 // 0x20
    virtual u32 GetFree(void) = 0;                                 // 0x24
    virtual u32 GetSize(void) = 0;                                 // 0x28
    virtual void Verify(void) = 0;                                 // 0x2C
    virtual void vf30(void) = 0;                                   // 0x30
    virtual void vf34(void) = 0;                                   // 0x34
    virtual void Dump(int flags) = 0;                              // 0x38
    virtual void Align(s32 align) = 0;                             // 0x3C
    virtual const char* GetName(void* p) = 0;                      // 0x40
};

class LightStack : public Allocator {
public:
    u8* Top(void);
    // Unused light stack. Collapse tests this signed byte count before looking for a freed block at the top.
    s32 Used(void) const { return used; }
    virtual void Init(void* base, u32 size);
    virtual void Shutdown(void);
    virtual void* Alloc(s32 size, const char* name, int type);
    virtual void Free(void* p, int type);
    virtual void* Avail(u32 size);
    // Unused light stack range test. Includes the base and excludes the end of the full arena.
    virtual int Contains(void* p) { return (u8*)p >= base && (u8*)p < base + size; }
    // Unused virtual query for the light stack's byte count, including block headers, tails and alignment.
    virtual u32 GetUsed(void) { return used; }
    // Unused light stack query. Subtracts the top offset from capacity, so buried freed blocks still count as used.
    virtual u32 GetFree(void) { return size - used; }
    // Unused virtual query for the full light stack capacity supplied at initialization.
    virtual u32 GetSize(void) { return size; }
    // Unused empty verification slot. The block cookie walk belongs to StackHeap.
    virtual void Verify(void) {}
    // Unused light stack slot at 0x30. It takes no arguments and makes no changes.
    virtual void vf30(void) {}
    // Unused light stack slot at 0x34. It returns without touching the allocator.
    virtual void vf34(void) {}
    virtual void Dump(int flags);
    virtual void Align(s32 align);
    virtual const char* GetName(void* p);

    void Collapse(void);

    // Unused: no LightStack is ever made, so base, used, size and peak are never set.
    u8* base;  // offset 0x4
    // Bytes from base to the top, counting block headers, tails and alignment.
    s32 used;  // offset 0x8
    s32 size;  // offset 0xC
    s32 peak;  // offset 0x10
};

class StackHeap : public Allocator {
public:
    virtual void Init(void* base, u32 size);
    virtual void Shutdown(void);
    virtual void* Alloc(s32 size, const char* name, int type);
    virtual void Free(void* p, int type);
    virtual void* Avail(u32 size);
    // Tests the full half-open arena range. MemFree checks MEM1 and sends every other pointer it handles to MEM2.
    virtual int Contains(void* p) { return (u8*)p >= base && (u8*)p < base + size; }
    // Unused virtual query for bytes up to the heap top. GetHeapUsedBytes reads the field directly.
    virtual u32 GetUsed(void) { return used; }
    // Unused virtual query for capacity above the heap top. It does not deduct the next block's overhead.
    virtual u32 GetFree(void) { return size - used; }
    // Unused virtual query for the arena's original byte capacity, independent of the current heap top.
    virtual u32 GetSize(void) { return size; }
    virtual void Verify(void);
    // Unused StackHeap slot at 0x30. The empty body leaves the heap untouched.
    virtual void vf30(void) {}
    // Unused StackHeap slot at 0x34. It performs no work before returning.
    virtual void vf34(void) {}
    virtual void Dump(int flags);
    // For alignments over 64 bytes, the heap adds padding if the next
    // payload would be misaligned. The padding block is marked free.
    virtual void Align(s32 align) {
        if (align > 64) {
            UPtrInt top = (UPtrInt)base + used;
            if ((top + sizeof(StackBlock)) & (align - 1)) {
                void* p = Alloc((align - ((top + 2 * sizeof(StackBlock)) & (align - 1))) & (align - 1), "internal", 3);
                ((StackBlock*)p - 1)->inUse = 0;
            }
        }
    }
    virtual const char* GetName(void* p);

    StackBlock* FindFree(u32 size);

    // Bytes from base to the end of the top block, headers included.
    s32 used;           // offset 0x4
    s32 size;           // offset 0x8
    u8* base;           // offset 0xC
    // Newest block not yet popped, 0 when empty; each block's prev leads down.
    StackBlock* top;    // offset 0x10
    s32 peak;           // offset 0x14
    // Starts at 0x02000000, below any Wii address, so it never changes; only silent DebugPrint output reads it.
    u8* lowest;         // offset 0x18
    // Highest block end so far; only Shutdown's silent DebugPrint reads it.
    u8* highest;        // offset 0x1C
};

}  // namespace

StackHeap gMem1Heap;  // MEM1
StackHeap gMem2Heap;  // MEM2
u8 gMemEnabled;   // enabled
u8 gNextAllocFromMem2;   // next alloc from MEM2
const char* gDefaultNewName;  // default new name
u8 gMemPanicIfDisabled;   // warn when disabled
s32 gNextAllocAlign;  // next alloc alignment
s32 gMemoryInitialized;
void* gMem1HeapBase;
void* gNewDisabledReturn;

// The name of the allocation type (0 "new[]", 1 "MemAlloc", 2 "MemAllocPhys", 3 "new"), or "unknown".
const char* GetAllocationTypeName(int type) {
    const char* table[4] = {"new[]", "MemAlloc", "MemAllocPhys", "new"};
    if (type >= 0 && type < sizeof(table) / sizeof(table[0])) {
        return table[type];
    }
    return "unknown";
}

// Rounds up by a power-of-two mask. StackHeap uses 4 for cookie offsets and 64 for allocation sizes.
u32 MemAlignUp(u32 x, u32 a) { return (x + a - 1) & ~(a - 1); }

// Empty marker at memory startup. The unused MemVerifyAll calls it without checking any heap blocks.
void MemDebugMark(const char* name) {}

// Sets gMem1Heap and gMem2Heap up over the MEM1 and MEM2 arenas and returns 1; KernelInit's argument is unused.
int InitializeMemorySystem(u32 unused) {
    void* base0;
    void* base1;
    u32 size0;
    u32 size1;
    MemDebugMark("MemBegin");
    gMemoryInitialized = 1;
    gNextAllocAlign = 0;
    base1 = 0;
    size1 = 0;
    GetMemoryArena(0, &base0, &size0);
    GetMemoryArena(1, &base1, &size1);
    gMem1Heap.Init(base0, size0);
    gMem2Heap.Init(base1, size1);
    gMem1HeapBase = base0;
    return 1;
}

void VerifyHeap(void* p);

// Shuts down both stack heaps, then clears the MEM1 base and initialization flag.
// VerifyHeap is empty.
void ShutdownMemorySystems(void) {
    gMem1Heap.Shutdown();
    gMem2Heap.Shutdown();
    VerifyHeap(gMem1HeapBase);
    gMem1HeapBase = 0;
    gMemoryInitialized = 0;
}

// Stripped from ET; only its string remains.
void MemVerifyAll(void) { MemDebugMark("MemVerify"); }

// Empty hook after the new window's widgets open and its first fade callback runs.
void OnWindowOpened(void) {}

// Stores a one-shot alignment for the next typed allocation. Only requests above 64 can add heap padding.
void SetMemAlignment(s32 align) { gNextAllocAlign = align; }

// Selects MEM2 for the next typed allocation if its heap has positive size, or MEM1 otherwise.
void UseMem2ForNextAlloc(void) { gNextAllocFromMem2 = gMem2Heap.size > 0; }

// The bytes used in arena 0 or 1; 0 for any other arena.
s32 GetHeapUsedBytes(int arena) {
    if (arena == 0) {
        return gMem1Heap.used;
    }
    if (arena == 1) {
        return gMem2Heap.used;
    }
    return 0;
}

// Allocates from the second heap when gNextAllocFromMem2 is set, else from the first (after any pending alignment for
// the next allocation), then clears that flag.
void* MemAllocTyped(const char* name, s32 size, int type) {
    void* p;
    ProfOnMemOp();
    if (!gMemEnabled && gMemPanicIfDisabled) {
        GamePanic("MemAlloc(%s): Subsystem is disabled.", name);
    }
    if (gNextAllocAlign) {
        if (!gNextAllocFromMem2) {
            gMem1Heap.Align(gNextAllocAlign);
        } else {
            gMem2Heap.Align(gNextAllocAlign);
        }
        gNextAllocAlign = 0;
    }
    if (gNextAllocFromMem2) {
        p = gMem2Heap.Alloc(size, name, type);
    } else {
        p = gMem1Heap.Alloc(size, name, type);
    }
    gNextAllocFromMem2 = 0;
    return p;
}

// MemAlloc / MemAllocPhys: allocation types 1 and 2, named by GetAllocationTypeName's table.
void* MemAlloc(const char* name, u32 size) { return MemAllocTyped(name, size, 1); }

// Allocates a type 2 block for MemFreeType2. All three resource callers request MEM2 and 128-byte alignment.
void* MemAllocPhys(const char* name, u32 size) { return MemAllocTyped(name, size, 2); }

// Allocates storage for a single object with the supplied name and type 3.
void* operator new(size_t size, const char* name) { return MemAllocTyped(name, size, 3); }

// Allocates named array storage with type 0 for delete[].
void* operator new[](size_t size, const char* name) { return MemAllocTyped(name, size, 0); }

// Enabled allocations use type 3 and the default name or <unknown>.
// With memory disabled, GamePanic does not return.
void* operator new(size_t size) {
    if (gMemEnabled) {
        return MemAllocTyped(gDefaultNewName ? gDefaultNewName : "<unknown>", size, 3);
    }
    GamePanic("new called with no name! (size == %d", size);
    return gNewDisabledReturn;
}

// Frees the block in the first heap when it contains it, else in the second; a null pointer is ignored while memory is
// enabled.
void MemFree(void* p, int type) {
    if (gMemEnabled && !p) {
        return;
    }
    ProfOnMemOp();
    if (!gMemEnabled && gMemPanicIfDisabled) {
        GamePanic("MemFree: Subsystem is disabled.");
    }
    if (gMem1Heap.Contains(p)) {
        gMem1Heap.Free(p, type);
    } else {
        gMem2Heap.Free(p, type);
    }
}

// Passes a MemAlloc block to MemFree with expected type 1.
void MemFreeType1(void* p) { MemFree(p, 1); }

// Passes a MemAllocPhys block to MemFree with expected type 2.
void MemFreeType2(void* p) { MemFree(p, 2); }

// Both forms of delete release storage through the game's allocator. A single object must match
// a single allocation (type 3), and an array must match an array allocation (type 0).
// Unused: both would ignore a null pointer if the allocator's enable switch were on. Startup leaves it off.
void operator delete(void* p) { MemFree(p, 3); }

void operator delete[](void* p) { MemFree(p, 0); }

// Stripped from ET; only their strings remain.
void* MemStrippedMalloc(size_t size) {
    GamePanic("Do not use malloc()");
    return 0;
}

// Unused free stub. Would call GamePanic without releasing the pointer.
void MemStrippedFree(void* p) { GamePanic("Do not use free()"); }

// Makes typed allocation and free call GamePanic when memory is disabled.
void MemForbidWhenDisabled(void) { gMemPanicIfDisabled = 1; }

// Clears the disabled-memory panic flag for typed allocations and frees.
void MemAllowWhenDisabled(void) { gMemPanicIfDisabled = 0; }

// Tells HeapGuard whether typed allocation and free are allowed while memory is disabled.
int IsMemAllowedWhenDisabled(void) { return gMemPanicIfDisabled == 0; }

// Shrinks a stack block by the amount (rounded down to a multiple of 64), takes it off the first heap's used count and
// writes the footer cookie at the new end.
void ShrinkStackBlock(void* p, u32 amount) {
    StackBlock* b = (StackBlock*)p - 1;
    amount &= ~63;
    b->size -= amount;
    b->request -= amount;
    gMem1Heap.used -= amount;
    int off = MemAlignUp(b->request, 4);
    *(u32*)((u8*)p + off) = STACK_COOKIE;
}

// Empty in the game.
void VerifyHeap(void* p) {}

// Starts the heap empty over s bytes at b (InitializeMemorySystem does MEM1 and MEM2); a null b is fatal unless s is 0.
void StackHeap::Init(void* b, u32 s) {
    size = s;
    used = 0;
    top = 0;
    base = (u8*)b;
    if (b) {
        DebugPrint("stackmem: base == 0x%x, size = %d", b, s);
        DebugPrint("stackmem: range == (0x%x --> 0x%x)", base, base + size);
        highest = 0;
        peak = 0;
        lowest = (u8*)0x02000000;
    } else if (s == 0) {
        highest = 0;
        peak = 0;
    } else {
        GamePanic("Can't alloc %dK", (s32)s / 1024);
    }
}

// Sends peak use and address limits to silent DebugPrint. Nonzero usage triggers Dump and GamePanic.
// Otherwise clears base. ShutdownMemorySystems calls this for both heaps.
void StackHeap::Shutdown(void) {
    DebugPrint("stackmem: Max alloc: %dK  Highest address: 0x%x (%dK)", peak / 1024, highest,
                (u32)(UPtrInt)highest >> 10);
    DebugPrint("stackmem: Lowest address: 0x%x (%dK)  Range: %dK", lowest, (u32)(UPtrInt)lowest >> 10,
                (u32)(highest - lowest) >> 10);
    DebugPrint("stackmem: Unused: %dK", (size - peak) / 1024);
    if (used) {
        Dump(1);
        GamePanic("stackmem: Memory not freed: stack_top != 0 (%d)", used);
    }
    base = 0;
}

// Returns null for every size, so StackHeap::Alloc skips its block reuse branch.
StackBlock* StackHeap::FindFree(u32 size) { return 0; }

// Allocates a block of the size rounded up to 64: FindFree always gives 0 here, so no free block is reused; the block
// is added at the top (not fitting is fatal, "exceeded stack"). The data is filled with the fill byte and guarded by
// cookies; used, peak, lowest and highest are updated.
void* StackHeap::Alloc(s32 size, const char* name, int type) {
    s32 orig = size;
    size = MemAlignUp(size, 64);
    StackBlock* b = FindFree(size);
    if (b) {
        sprintf(b->name, "?%s (%d)", name, size);
        b->inUse = 1;
        return b->data;
    }
    if (size + used + (int)sizeof(StackBlock) >= this->size) {
        Dump(1);
        GamePanic("MemAlloc(%s, %d): exceeded stack", name, size);
    }
    b = (StackBlock*)(base + used);
    memset(b, 0, sizeof(StackBlock));
    strcpy(b->name, name);
    b->inUse = 1;
    b->type = type;
    b->size = size;
    b->request = orig;
    b->cookie = STACK_COOKIE;
    b->prev = top;
    b->cookie2 = STACK_COOKIE;
    top = b;
    memset(b->data, FILL_BYTE, size);
    u8* data = b->data;
    u8* q;
    for (q = data + b->request; q < data + MemAlignUp(b->request, 4); q++) {
        *q = FILL_BYTE;
    }
    used += size + sizeof(StackBlock);
    if (used < this->size) {
        u32* c = (u32*)&b->data[MemAlignUp(b->request, 4)];
        *c = STACK_COOKIE;
    }
    peak = peak < used ? used : peak;
    data = b->data;
    u8* end = b->data + size;
    if (end >= highest) {
        highest = end;
    }
    if (data < lowest) {
        lowest = data;
    }
    return b->data;
}

// Checks the block's cookies, its fill bytes after the data, its in-use flag and its type (any mismatch is fatal),
// marks it free and releases the free blocks at the top of the stack.
void StackHeap::Free(void* p, int type) {
    StackBlock* b = (StackBlock*)p - 1;
    if (b->cookie != STACK_COOKIE) {
        GamePanic("MemFree: bad cookie at %x", b);
    }
    if (*(u32*)((u8*)p + MemAlignUp(((StackBlock*)p - 1)->request, 4)) != STACK_COOKIE) {
        GamePanic("MemFree: overrun: footer cookie corruption in %s", b->name);
    }
    for (u8* q = (u8*)p + b->request; q < (u8*)p + MemAlignUp(b->request, 4); q++) {
        if (*q != FILL_BYTE) {
            GamePanic("MemFree: overrun: footer cookie corruption (%x:@EOB+%d) in %s (%2.2x != %2.2x)", q,
                        q - ((u8*)p + b->request), b->name, *q, FILL_BYTE);
        }
    }
    if (b->cookie2 != STACK_COOKIE) {
        GamePanic("MemFree: underrun: header cookie corruption in %s (0x%x)", b->name, b->cookie2);
    }
    if (!b->inUse) {
        GamePanic("MemFree: %s not in use", b->name);
    }
    if (b->type != type) {
        GamePanic("MemFree: %s was allocated %s, freed %s", b->name, GetAllocationTypeName(b->type),
                  GetAllocationTypeName(type));
    }
    b->inUse = 0;
    while (top) {
        if (top->inUse) {
            break;
        }
        StackBlock* t = top;
        top = t->prev;
        t->prev = 0;
    }
    if (top) {
        used = ((u8*)top - base) + (top->size + sizeof(StackBlock));
    } else {
        used = 0;
    }
}

// With flag 1, checks block cookies and passes block details and heap totals to silent DebugPrint.
// A bad cookie still triggers GamePanic. Shutdown and Alloc call Dump before their own panics.
void StackHeap::Dump(int flags) {
    if (flags & 1) {
        DebugPrint("==================== Alloc Dump =======================");
        s32 off = 0;
        s32 wasted = 0;
        s32 count = 0;
        while (off < used) {
            StackBlock* b = (StackBlock*)(base + off);
            if (b->cookie != STACK_COOKIE) {
                GamePanic("MemDump fails %x", b);
            }
            bool internal = strcmp(b->name, "internal") == 0;
            DebugPrint("%s%-16.16s  %10d bytes  %10x", b->inUse && !internal ? "" : "!", b->name, b->size, b);
            if (!b->inUse) {
                wasted += b->size + sizeof(StackBlock);
            }
            count++;
            off += b->size + sizeof(StackBlock);
            if (!(off & 31)) {
                BusyWaitMilliseconds(1);
            }
        }
        s32 inUse = used;
        s32 total = size;
        DebugPrint("Stack Used: %dK/%dK   Free: %dK   Wasted: %dK", inUse / 1024, total / 1024,
                    (total - inUse) / 1024, wasted / 1024);
        DebugPrint(" %d allocations", count);
        DebugPrint("=======================================================");
    }
}

// Walks every block and checks its header cookie (a bad one is fatal).
void StackHeap::Verify(void) {
    for (s32 off = 0; off < used;) {
        StackBlock* b = (StackBlock*)(base + off);
        if (b->cookie != STACK_COOKIE) {
            GamePanic("MemVerifyAll fails %x", b);
        }
        off += b->size + sizeof(StackBlock);
    }
}

// The address where a block of s bytes (rounded up to 64) would start at the end of the heap, or NULL when it would
// not fit.
void* StackHeap::Avail(u32 s) {
    s = MemAlignUp(s, 64);
    if (used < size - (s32)s) {
        return base + size - s;
    }
    return 0;
}

// The name of the block, or "<unknown>" when its cookie is wrong.
const char* StackHeap::GetName(void* p) {
    StackBlock* b = (StackBlock*)p - 1;
    if (b->cookie != STACK_COOKIE) {
        return "<unknown>";
    }
    return b->name;
}

// Stores the caller's buffer and size and resets both used and peak to zero.
void LightStack::Init(void* b, u32 s) {
    base = (u8*)b;
    used = 0;
    size = s;
    peak = 0;
}

// Pads the light stack with a freed "internal" block so the next block's data starts a multiple of align past base.
void LightStack::Align(s32 align) {
    u8* b;
    s32 old = used;
    u32 pad = align - (old & (align - 1));
    if (pad < 0x30) {
        pad += align;
    }
    b = base;
    Alloc(pad - 0x30, "internal", 3);
    ((LightStackHead*)(b + old))->mark = kLightStackFreedMark;
}

// Unused LightStack shutdown hook. Would pass peak use and capacity in KiB to the silent debug printer.
void LightStack::Shutdown(void) { DebugPrint("LightStackAllocator: Max alloc %dK/%dK", peak / 1024, size / 1024); }

// First free byte: used when allocating a block and when collapsing the stack.
inline u8* LightStack::Top(void) { return base + used; }

// Allocates from the top of the light stack: the size rounded up to 16 plus 0x20 for the head mark (before)
// and the tail mark (after); running out of room is fatal. The data is filled with the fill byte and the peak updated.
void* LightStack::Alloc(s32 s, const char* name, int type) {
    u32 total;
    s32 aligned = MemAlignUp(s, 16);
    total = aligned + 0x20;
    if (total + used > size) {
        GamePanic("LightStackAlloc: Out of room for %s:%dK", name, aligned / 1024);
    }
    u8* blk = Top();
    LightStackHead* head = (LightStackHead*)blk;
    head->mark = kLightStackHeadMark;
    head->type = type;
    u8* data = blk + sizeof(LightStackHead);
    u8* end = Top();
    end += aligned;
    // end is blk + aligned, so the tail is one head past it: right after the data.
    LightStackTail* tail = (LightStackTail*)(end + sizeof(LightStackHead));
    tail->mark = kLightStackTailMark;
    tail->size = aligned;
    used += total;
    memset(data, FILL_BYTE, aligned);
    peak = MaxI(used, peak);
    return data;
}


// Pops freed blocks off the top of the light stack until the top block is in use or the stack is empty; Free calls it.
void LightStack::Collapse(void) {
    while (Used() > 0) {
        u8* blk = Top();
        blk = blk - 0x20 - ((LightStackTail*)blk - 1)->size;
        if (((LightStackHead*)blk)->mark == kLightStackHeadMark) {
            return;
        }
        used = blk - base;
    }
}

// Marks the block freed and collapses the stack. Unlike StackHeap::Free it checks no marks and ignores type.
void LightStack::Free(void* p, int type) {
    ((LightStackHead*)p - 1)->mark = kLightStackFreedMark;
    Collapse();
}

// Rounds s up to a multiple of 64 and subtracts it from size. Returns base plus that offset
// only if the offset exceeds used, or zero otherwise.
void* LightStack::Avail(u32 s) {
    s32 a = MemAlignUp(s, 64);
    if (used < size - a) {
        return base + size - a;
    }
    return 0;
}

// Unused LightStack dump. Would send current use and capacity in KiB to the silent debug printer, ignoring flags.
void LightStack::Dump(int flags) { DebugPrint("Lite Allocator, using %dK/%dK", used / 1024, size / 1024); }

// Unused LightStack lookup. Would return "<unknown>" for any pointer.
const char* LightStack::GetName(void* p) { return "<unknown>"; }
