// Load pool (0x8013420C-0x801345D8): fixed-size buffer slots filled by asynchronous resource streams
// (at most three in flight), with a completion callback per slot. Names are guesses.
// Talks to: res.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/asyncres.h"


extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
AsyncResource* ResourceGetStream(const char* name, u32 type, u32* info);  // ResourceGetStream
void DeleteAsyncResource(AsyncResource* r);                                 // ResourceStreamClose
}

void* operator new[](size_t size, const char* tag);

typedef void (*LoadCallback)(u8* data, s32 size, void* arg);

struct LoadSlot {
    s32 state;           // offset 0x0 (0 free, 1 loading, 2 done)
    u8* buf;             // offset 0x4
    AsyncResource* res;  // offset 0x8
    LoadCallback cb;     // offset 0xC
    void* arg;           // offset 0x10
    s32 size;            // offset 0x14
};

#include "game/loadpool.h"


extern "C" {

LoadPool* InitializeLoadPool(LoadPool* pool, s32 count, s32 slotSize) {
    pool->count = count;
    pool->slotSize = slotSize;
    pool->buf = new ("loadbuf") u8[count * slotSize];
    pool->slots = new ("loadlost") LoadSlot[pool->count];
    for (int i = 0; i < pool->count; i++) {
        LoadSlot* s = &pool->slots[i];
        s->buf = pool->buf + i * pool->slotSize;
        s->state = 0;
        s->res = 0;
    }
    return pool;
}

}  // extern "C"

LoadPool::~LoadPool(void) {
    for (int i = 0; i < count; i++) {
        LoadSlot* s = &slots[i];
        if (s->state != 0 && s->state == 1) {
            DebugPrint("loadpool: canceling stream...");
            s->res->Cancel();
            DeleteAsyncResource(s->res);
        }
    }
    delete[] slots;
    delete[] buf;
}

extern "C" {

void PollLoadPool(LoadPool* pool) {
    for (int i = 0; i < pool->count; i++) {
        LoadSlot* s = &pool->slots[i];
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

int StartPoolLoad(LoadPool* pool, const char* name, u32 type, u32* info, LoadCallback cb, void* arg, s32 offset,
                s32 size) {
    int i;
    int active = 0;
    for (i = 0; i < pool->count; i++) {
        if (pool->slots[i].state == 1) {
            active++;
        }
    }
    if (active >= 3) {
        return -1;
    }
    for (i = 0; i < pool->count; i++) {
        LoadSlot* s = &pool->slots[i];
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
            if (size > pool->slotSize) {
                GamePanic("loadpool: resource %s too big (%d > %d)", name, size, pool->slotSize);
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

int FreeLoadPoolSlot(LoadPool* pool, int i) {
    if (pool->slots[i].state == 1) {
        return 0;
    }
    pool->slots[i].state = 0;
    return 1;
}

}  // extern "C"
