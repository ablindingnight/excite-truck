// Load pool: fixed-size buffer slots filled by asynchronous resource streams
// (at most three in flight), with a completion callback per slot.
// Talks to: res.
#include "game/mem.h"
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/asyncres.h"
#include "game/res.h"
#include "game/loadpool.h"




// Unused in the US game: only terrain model pools make a LoadPool, and every shipped terchunk.val has count 0.
struct LoadSlot {
    s32 state;           // offset 0x0 (0 free, 1 loading, 2 done)
    // This slot's slotSize piece of the pool's buffer.
    u8* buf;             // offset 0x4
    // The async stream being loaded, 0 when none.
    AsyncResource* res;  // offset 0x8
    // Called by Poll with the data, its size and arg when the load is done; may be 0.
    LoadCallback cb;     // offset 0xC
    void* arg;           // offset 0x10
    // Bytes requested (the resource's full length when StartLoad got 0 or less); never read.
    s32 size;            // offset 0x14
};


// Allocates one buffer of n * size bytes and n slots; every slot is free and owns its size bytes of the buffer.
LoadPool::LoadPool(s32 n, s32 size) {
    count = n;
    slotSize = size;
    buf = new ("loadbuf") u8[n * size];
    slots = new ("loadlost") LoadSlot[count];
    for (int i = 0; i < count; i++) {
        LoadSlot* s = &slots[i];
        s->buf = buf + i * slotSize;
        s->state = 0;
        s->res = 0;
    }
}

// Cancels every slot that is still loading, then frees the slots and the buffer.
LoadPool::~LoadPool(void) {
    for (int i = 0; i < count; i++) {
        LoadSlot* s = &slots[i];
        if (s->state == 0) {
            continue;
        }
        if (s->state == 1) {
            DebugPrint("loadpool: canceling stream...");
            s->res->Cancel();
            DeleteAsyncResource(s->res);
        }
    }
    delete[] slots;
    delete[] buf;
}

// For each loading slot, checks its stream; once the data is in, the slot becomes done, the stream is deleted and the
// callback (if any) is called with the data, its size and the slot's argument. A done slot stays taken until
// FreeSlot.
void LoadPool::Poll(void) {
    for (int i = 0; i < count; i++) {
        LoadSlot* s = &slots[i];
        if (s->state == 1) {
            s32 size = 0;
            u8* data = s->res->Poll(&size);
            if (data) {
                s->state = 2;
                DeleteAsyncResource(s->res);
                s->res = 0;
                if (s->cb) {
                    s->cb(data, size, s->arg);
                }
            }
        }
    }
}

// Starts loading size bytes from offset of the named resource into the first free slot and returns the slot number;
// -1 when 3 slots are already loading or none is free. A size of 0 or less means the resource's full length, so it is
// the whole resource only for offset 0 (with an offset above 0 that is a fatal error). A missing resource, a size
// above the slot size, or a range past the end of the resource is a fatal error.
int LoadPool::StartLoad(const char* name, u32 type, u32* info, LoadCallback cb, void* arg, s32 offset, s32 size) {
    int i;
    int active = 0;
    for (i = 0; i < count; i++) {
        if (slots[i].state == 1) {
            active++;
        }
    }
    if (active >= 3) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        LoadSlot* s = &slots[i];
        if (s->state == 0) {
            s32 total;
            s->state = 1;
            s->res = ResourceGetStream(name, type, info);
            if (!s->res) {
                GamePanic("loadpool: can't load %s", name);
            }
            s->cb = cb;
            s->arg = arg;
            total = s->res->Span();
            if (size <= 0) {
                size = total;
            }
            if (size > slotSize) {
                GamePanic("loadpool: resource %s too big (%d > %d)", name, size, slotSize);
            }
            if (offset + size > total) {
                GamePanic("loadpool: requesting more than %d bytes at %d+%d", total, offset, size);
            }
            s->size = size;
            s->res->Load(s->buf, size, offset);
            return i;
        }
    }
    return -1;
}

// Frees slot i and returns 1; returns 0 and leaves it alone while it is still loading.
int LoadPool::FreeSlot(int i) {
    if (slots[i].state == 1) {
        return 0;
    }
    slots[i].state = 0;
    return 1;
}
