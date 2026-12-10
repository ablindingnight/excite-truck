// Memory (0x801281A0-0x801292CC): MemAlloc/MemFree and the global operator new/delete on top of two
// "stackmem" heaps (MEM1/MEM2) with cookie-checked block headers, plus the light stack allocator.
// Names are guesses.
// Each allocation carries a text tag. Talks to: kernel, memarena; used everywhere.
#include "game/common.h"
#include "game/moduletag.h"

#define STACK_COOKIE 0x53544B41  // 'STKA'
#define FILL_BYTE 0xE3

extern "C" {
void* memset(void* p, int c, size_t n);
char* strcpy(char* dst, const char* src);
int strcmp(const char* a, const char* b);
int sprintf(char* buf, const char* fmt, ...);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void DebugPrint(const char* fmt, ...);  // debug print
void GetMemoryArena(int arena, void** base, u32* size);
void BusyWaitMilliseconds(int unk);
void fn_80127964(void);
}

struct StackBlock {
    u32 cookie;          // offset 0x0
    char name[0x20];     // offset 0x4
    u8 inUse;            // offset 0x24
    u32 size;            // offset 0x28
    u32 request;         // offset 0x2C
    s32 type;            // offset 0x30
    StackBlock* prev;    // offset 0x34
    u8 pad38[0x4];
    u32 cookie2;  // offset 0x3C
    u8 data[];    // offset 0x40
};

namespace {

class Allocator {
public:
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
    s32 Used(void) const { return used; }
    virtual void Init(void* base, u32 size);
    virtual void Shutdown(void);
    virtual void* Alloc(s32 size, const char* name, int type);
    virtual void Free(void* p, int type);
    virtual void* Avail(u32 size);
    virtual int Contains(void* p) { return (u8*)p >= base && (u8*)p < base + size; }
    virtual u32 GetUsed(void) { return used; }
    virtual u32 GetFree(void) { return size - used; }
    virtual u32 GetSize(void) { return size; }
    virtual void Verify(void) {}
    virtual void vf30(void) {}
    virtual void vf34(void) {}
    virtual void Dump(int flags);
    virtual void Align(s32 align);
    virtual const char* GetName(void* p);

    void Collapse(void);

    u8* base;  // offset 0x4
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
    virtual int Contains(void* p) { return (u8*)p >= base && (u8*)p < base + size; }
    virtual u32 GetUsed(void) { return used; }
    virtual u32 GetFree(void) { return size - used; }
    virtual u32 GetSize(void) { return size; }
    virtual void Verify(void);
    virtual void vf30(void) {}
    virtual void vf34(void) {}
    virtual void Dump(int flags);
    virtual void Align(s32 align) {
        if (align > 64) {
            u32 top = (u32)base + used;
            if ((top + 64) & (align - 1)) {
                u8* p = (u8*)Alloc((align - ((top + 128) & (align - 1))) & (align - 1), "internal", 3);
                ((StackBlock*)p - 1)->inUse = 0;
            }
        }
    }
    virtual const char* GetName(void* p);

    StackBlock* FindFree(u32 size);

    s32 used;           // offset 0x4
    s32 size;           // offset 0x8
    u8* base;           // offset 0xC
    StackBlock* top;    // offset 0x10
    s32 peak;           // offset 0x14
    u8* lowest;         // offset 0x18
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

static inline u32 AlignUp(u32 x, u32 a);

extern "C" {

const char* GetAllocationTypeName(int type) {
    const char* table[4] = {"new[]", "MemAlloc", "MemAllocPhys", "new"};
    if (type >= 0 && type < sizeof(table) / sizeof(table[0])) {
        return table[type];
    }
    return "unknown";
}

u32 MemAlignUp(u32 x, u32 a) { return (x + a - 1) & ~(a - 1); }

void fn_80128208(const char* name) {}

int InitializeMemorySystem(u32) {
    void* base0;
    void* base1;
    u32 size0;
    u32 size1;
    fn_80128208("MemBegin");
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

void ShutdownMemorySystems(void) {
    gMem1Heap.Shutdown();
    gMem2Heap.Shutdown();
    VerifyHeap(gMem1HeapBase);
    gMem1HeapBase = 0;
    gMemoryInitialized = 0;
}

// Stripped from ET; only its string remains.
void MemVerifyAll(void) { fn_80128208("MemVerify"); }

void fn_801282E8(void) {}

void SetMemAlignment(s32 align) { gNextAllocAlign = align; }

void UseMem2ForNextAlloc(void) { gNextAllocFromMem2 = gMem2Heap.size > 0; }

s32 GetHeapUsedBytes(int arena) {
    if (arena == 0) {
        return gMem1Heap.used;
    }
    if (arena == 1) {
        return gMem2Heap.used;
    }
    return 0;
}

void* MemAllocTyped(const char* name, s32 size, int type) {
    void* p;
    fn_80127964();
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

void* MemAllocPhys(const char* name, u32 size) { return MemAllocTyped(name, size, 2); }

}  // extern "C"

void* operator new(size_t size, const char* name) { return MemAllocTyped(name, size, 3); }

void* operator new[](size_t size, const char* name) { return MemAllocTyped(name, size, 0); }

void* operator new(size_t size) {
    if (gMemEnabled) {
        return MemAllocTyped(gDefaultNewName ? gDefaultNewName : "<unknown>", size, 3);
    }
    GamePanic("new called with no name! (size == %d", size);
    return gNewDisabledReturn;
}

extern "C" {

void MemFree(void* p, int type) {
    if (gMemEnabled && !p) {
        return;
    }
    fn_80127964();
    if (!gMemEnabled && gMemPanicIfDisabled) {
        GamePanic("MemFree: Subsystem is disabled.");
    }
    if (gMem1Heap.Contains(p)) {
        gMem1Heap.Free(p, type);
    } else {
        gMem2Heap.Free(p, type);
    }
}

void MemFreeType1(void* p) { MemFree(p, 1); }

void MemFreeType2(void* p) { MemFree(p, 2); }

}  // extern "C"

void operator delete(void* p) { MemFree(p, 3); }

void operator delete[](void* p) { MemFree(p, 0); }

extern "C" {

// Stripped from ET; only their strings remain.
void* MemStrippedMalloc(size_t size) {
    GamePanic("Do not use malloc()");
    return 0;
}

void MemStrippedFree(void* p) { GamePanic("Do not use free()"); }

void MemForbidWhenDisabled(void) { gMemPanicIfDisabled = 1; }

void MemAllowWhenDisabled(void) { gMemPanicIfDisabled = 0; }

int IsMemAllowedWhenDisabled(void) { return gMemPanicIfDisabled == 0; }

void ShrinkStackBlock(void* p, u32 amount) {
    StackBlock* b = (StackBlock*)p - 1;
    amount &= ~63;
    b->size -= amount;
    b->request -= amount;
    gMem1Heap.used -= amount;
    int off = MemAlignUp(b->request, 4);
    *(u32*)((u8*)p + off) = STACK_COOKIE;
}

void VerifyHeap(void* p) {}

}  // extern "C"

static inline u32 AlignUp(u32 x, u32 a) { return MemAlignUp(x, a); }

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

void StackHeap::Shutdown(void) {
    DebugPrint("stackmem: Max alloc: %dK  Highest address: 0x%x (%dK)", peak / 1024, highest,
                (u32)highest >> 10);
    DebugPrint("stackmem: Lowest address: 0x%x (%dK)  Range: %dK", lowest, (u32)lowest >> 10,
                (u32)(highest - lowest) >> 10);
    DebugPrint("stackmem: Unused: %dK", (size - peak) / 1024);
    if (used) {
        Dump(1);
        GamePanic("stackmem: Memory not freed: stack_top != 0 (%d)", used);
    }
    base = 0;
}

StackBlock* StackHeap::FindFree(u32 size) { return 0; }

void* StackHeap::Alloc(s32 size, const char* name, int type) {
    s32 orig = size;
    size = AlignUp(size, 64);
    StackBlock* b = FindFree(size);
    if (b) {
        sprintf(b->name, "?%s (%d)", name, size);
        b->inUse = 1;
        return b->data;
    }
    if (size + used + 64 >= this->size) {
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
    {
        u8* data = b->data;
        u8* q;
        for (q = data + b->request; q < data + AlignUp(b->request, 4); q++) {
            *q = FILL_BYTE;
        }
    }
    used += size + 64;
    if (used < this->size) {
        u32* c = (u32*)&b->data[AlignUp(b->request, 4)];
        *c = STACK_COOKIE;
    }
    peak = peak < used ? used : peak;
    {
        u8* data = b->data;
        u8* end = (u8*)b + 64 + size;
        if (end >= highest) {
            highest = end;
        }
        if (data < lowest) {
            lowest = data;
        }
    }
    return b->data;
}

void StackHeap::Free(void* p, int type) {
    StackBlock* b = (StackBlock*)p - 1;
    if (b->cookie != STACK_COOKIE) {
        GamePanic("MemFree: bad cookie at %x", b);
    }
    if (*(u32*)((u8*)p + AlignUp(((StackBlock*)p - 1)->request, 4)) != STACK_COOKIE) {
        GamePanic("MemFree: overrun: footer cookie corruption in %s", b->name);
    }
    for (u8* q = (u8*)p + b->request; q < (u8*)p + AlignUp(b->request, 4); q++) {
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
        GamePanic("MemFree: %s was allocated %s, freed %s", b->name, GetAllocationTypeName(b->type), GetAllocationTypeName(type));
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
        used = ((u8*)top - base) + (top->size + 64);
    } else {
        used = 0;
    }
}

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
                wasted += b->size + 64;
            }
            count++;
            off += b->size + 64;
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

void StackHeap::Verify(void) {
    for (s32 off = 0; off < used;) {
        StackBlock* b = (StackBlock*)(base + off);
        if (b->cookie != STACK_COOKIE) {
            GamePanic("MemVerifyAll fails %x", b);
        }
        off += b->size + 64;
    }
}

void* StackHeap::Avail(u32 s) {
    s = AlignUp(s, 64);
    if (used < size - (s32)s) {
        return base + size - s;
    }
    return 0;
}

const char* StackHeap::GetName(void* p) {
    StackBlock* b = (StackBlock*)p - 1;
    if (b->cookie != STACK_COOKIE) {
        return "<unknown>";
    }
    return b->name;
}

void LightStack::Init(void* b, u32 s) {
    base = (u8*)b;
    used = 0;
    size = s;
    peak = 0;
}

void LightStack::Align(s32 align) {
    u8* b;
    s32 old = used;
    u32 pad = align - (old & (align - 1));
    if (pad < 0x30) {
        pad += align;
    }
    b = base;
    Alloc(pad - 0x30, "internal", 3);
    *(u32*)(b + old) = 0x06630216;
}

void LightStack::Shutdown(void) { DebugPrint("LightStackAllocator: Max alloc %dK/%dK", peak / 1024, size / 1024); }

void* LightStack::Alloc(s32 s, const char* name, int type) {
    u32 total;
    s32 aligned = AlignUp(s, 16);
    total = aligned + 0x20;
    if (total + used > size) {
        GamePanic("LightStackAlloc: Out of room for %s:%dK", name, aligned / 1024);
    }
    u8* blk = base + used;
    *(u32*)blk = 0xAAAA5555;
    ((s32*)blk)[1] = type;
    u8* data = blk + 0x10;
    {
        u8* end = base + used;
        u32* foot = (u32*)(end + aligned);
        foot[4] = 0xFEEDFACE;
        foot[5] = aligned;
    }
    used += total;
    memset(data, FILL_BYTE, aligned);
    peak = used > peak ? used : peak;
    return data;
}

/* Helper name unproven: first free byte of the stack. */
inline u8* LightStack::Top(void) {
    return base + used;
}

void LightStack::Collapse(void) {
    while (Used() > 0) {
        u8* blk = Top();
        blk = blk - 0x20 - *(u32*)(blk - 0xC);
        if (*(u32*)blk == 0xAAAA5555) {
            return;
        }
        used = blk - base;
    }
}

void LightStack::Free(void* p, int type) {
    *(u32*)((u8*)p - 0x10) = 0x06630216;
    Collapse();
}

void* LightStack::Avail(u32 s) {
    s32 a = AlignUp(s, 64);
    if (used < size - a) {
        return base + size - a;
    }
    return 0;
}

void LightStack::Dump(int flags) { DebugPrint("Lite Allocator, using %dK/%dK", used / 1024, size / 1024); }

const char* LightStack::GetName(void* p) { return "<unknown>"; }
