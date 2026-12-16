#ifndef GAME_MEM_H
#define GAME_MEM_H
// mem.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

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

#endif

static inline void CopyBytesForward(u8* dst, const u8* src, int n) {
    while (--n >= 0) {
        *dst++ = *src++;
    }
}

#endif
