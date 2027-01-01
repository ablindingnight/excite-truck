#ifndef GAME_LOADPOOL_H
#define GAME_LOADPOOL_H

#include "game/common.h"

struct LoadSlot;  // loadpool.cpp

typedef void (*LoadCallback)(u8* data, s32 size, void* arg);

// Unused: terrain models would share memory for background reads. US tracks list no terrain pieces to load here.
class LoadPool {
public:
    LoadPool(s32 n, s32 size);
    ~LoadPool(void);

    void Poll(void);
    int StartLoad(const char* name, u32 type, u32* info, LoadCallback cb, void* arg, s32 offset, s32 size);
    int FreeSlot(int i);

    // Unused: one allocation would hold all the buffers, one after another.
    u8* buf;          // offset 0x0
    // Unused: would count the buffers, including those waiting for a request.
    s32 count;        // offset 0x4
    // Unused: would set the spacing between buffers and the largest request in bytes.
    s32 slotSize;     // offset 0x8
    // Unused: one record per buffer would track whether it was free, loading or waiting for release.
    LoadSlot* slots;  // offset 0xC
};

#endif
