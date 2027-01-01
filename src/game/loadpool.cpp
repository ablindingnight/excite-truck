// Unused: this loader would read pieces of terrain scenery in the background. All eight US
// terchunk.val files list zero pieces, so the game never creates the loader.
// The terrain code would reserve 32 equal buffers of 128 KiB in one allocation and allow up to
// three reads at once. Each model request would ask for all the disc sectors covering the file,
// including padding. A request too large for one buffer would stop the game.
// A model already in memory would be copied instead of read from disc. When the read finished, the game
// would prepare the model for drawing if still needed. The buffer would stay occupied either way.
// The game would have to release the buffer separately or discard the whole pool.
// Talks to: terchunk, modelpool, res.
#include "game/mem.h"
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/asyncres.h"
#include "game/res.h"
#include "game/loadpool.h"




// Unused: each terrain read would have its own part of the buffer and a way to report completion.
struct LoadSlot {
    s32 state;           // offset 0x0 (0 free, 1 loading, 2 done)
    // Unused: this read would use one fixed-size part of the shared memory.
    u8* buf;             // offset 0x4
    // Unused: the stream would be kept here until the read finished or was cancelled.
    AsyncResource* res;  // offset 0x8
    // Unused: a request could specify work to do when the data arrived. Terrain would use this to prepare a model.
    LoadCallback cb;     // offset 0xC
    void* arg;           // offset 0x10
    // Unused: would record the requested byte count including any sector padding. Nothing reads it back.
    s32 size;            // offset 0x14
};


// Unused: would divide one allocation into equal buffers and mark each one free.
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

// Unused: would cancel outstanding reads before freeing the records and shared memory.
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

// Unused: would check each read in progress. Once the data arrived, the loader would close the stream
// and do any work requested for completion. For terrain, the game would get the data, the file size
// without padding and the model identity. It would prepare the model for drawing only if still needed.
// The completed read would still hold its buffer until explicitly released.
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

// Unused: would start a read in the first free buffer and return its number. Three reads underway
// or no free buffer would return minus one. A missing file or wrong type would stop the game.
// A nonpositive size would request the full span of 2048-byte sectors covering the file, including padding.
// The game would stop if the request exceeded one buffer or the starting offset plus the requested
// size exceeded that span. The terrain loader would ask for the full span starting at offset zero.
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

// Unused: would refuse to release a buffer during a read. Otherwise it would mark the buffer free
// and report success, even if already free.
int LoadPool::FreeSlot(int i) {
    if (slots[i].state == 1) {
        return 0;
    }
    slots[i].state = 0;
    return 1;
}
