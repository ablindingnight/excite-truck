#ifndef GAME_LOADPOOL_H
#define GAME_LOADPOOL_H

#include "game/common.h"

struct LoadSlot;  // loadpool.cpp

typedef void (*LoadCallback)(u8* data, s32 size, void* arg);

// A pool of asynchronous load slots over one buffer (loadpool.cpp); modelpool owns one.
class LoadPool {
public:
    LoadPool(s32 n, s32 size);
    ~LoadPool(void);

    void Poll(void);
    int StartLoad(const char* name, u32 type, u32* info, LoadCallback cb, void* arg, s32 offset, s32 size);
    int FreeSlot(int i);

    // One allocation for all load slots. Slot i reads into the slice starting at i times slotSize.
    u8* buf;          // offset 0x0
    // Slots in the pool, from the constructor; slots and buf are sized by it, and every slot loop runs to it.
    s32 count;        // offset 0x4
    // Byte stride between slot buffers and maximum load size. A nonpositive request uses the full resource size.
    s32 slotSize;     // offset 0x8
    // The count slot records, each with its slice of buf; StartLoad takes a free one, Poll and FreeSlot step them.
    LoadSlot* slots;  // offset 0xC
};

#endif
