#ifndef GAME_LOADPOOL_H
#define GAME_LOADPOOL_H

#include "game/common.h"

struct LoadSlot;  // loadpool.cpp

// A pool of asynchronous load slots over one buffer (loadpool.cpp); modelpool owns one. Names are guesses.
class LoadPool {
public:
    ~LoadPool(void);

    u8* buf;          // offset 0x0
    s32 count;        // offset 0x4
    s32 slotSize;     // offset 0x8
    LoadSlot* slots;  // offset 0xC
};

typedef void (*LoadCallback)(u8* data, s32 size, void* arg);

extern "C" {
LoadPool* InitializeLoadPool(LoadPool* pool, s32 count, s32 slotSize);
void PollLoadPool(LoadPool* pool);
int FreeLoadPoolSlot(LoadPool* pool, int i);
int StartPoolLoad(LoadPool* pool, const char* name, u32 type, u32* info, LoadCallback cb, void* arg, s32 offset,
                  s32 size);
}

#endif
