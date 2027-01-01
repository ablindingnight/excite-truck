// Unused: streaming terrain models in Excite Race, Challenge, Versus and Tutorial. The sole caller, terchunk.cpp,
// needs a positive chunklist count. All eight US terchunk.val tables give 0. The far models load separately.
// A pool ("modpool") would reserve one named slot per terrain chunk, sharing 32 load buffers of 128 KiB each.
// A request stamps the slot even if it cannot start a load. A completed load for a slot still in use builds
// the display lists and gets a model instance. A released slot instead goes idle.
// Update tries to free old load handles first. If at least 32 slots are still busy it unloads the ready model
// requested longest ago, if any. It then polls for completed loads. Eviction keeps the chunk's name reserved.
// Talks to: terchunk, loadpool, model.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/modelpool.h"
#include "game/modelinfo.h"
#include "game/model.h"
#include "game/log.h"
#include "game/moduletag.h"

#include "game/loadpool.h"


namespace {
extern char kModelPoolTag[];
extern char kLoadPoolTag[];
}

struct ModelPool;

struct ModelSlot {
    // Initializes a model pool slot as unused in state 0 with no model,
    // instance, load handle or timestamp.
    ModelSlot(void) {
        pool = 0;
        used = 0;
        state = 0;
        inst = -1;
        model = 0;
        handle = -1;
        stamp = -1;
    }
    // Releases a loaded slot's model primitives and instance, moving it
    // from state 2 to state 3 until its load handle is freed.
    void Unload(void) {
        if (state == 2) {
            FreeModelPrims(model);
            ReleaseModel(inst);
            inst = -1;
            model = 0;
            state = 3;
        }
    }

    // Model pools serve terrain chunks only; shipped tracks have none, so no slot is ever used.
    u8 used;          // offset 0x0
    ModelPool* pool;  // offset 0x4
    char name[0x20];  // offset 0x8
    // Never read.
    s32 arg;          // offset 0x28
    // LoadPool handle of the load, -1 when none.
    s32 handle;       // offset 0x2C
    // The loaded 'MODL' data, 0 until loaded.
    ModelInfo* model; // offset 0x30
    // Model instance once loaded, else -1.
    s32 inst;         // offset 0x34
    s32 state;        // offset 0x38 (0 free, 1 loading, 2 loaded, 3 unloading)
    // ModelPool::time at the last request; the oldest loaded model is unloaded first.
    s32 stamp;        // offset 0x3C
};

// Unused in the US game: only terrain chunks make a model pool, and every shipped terchunk count is 0.
struct ModelPool {
    // Creates the load pool with max_loads and slotSize, allocates n model slots and starts time at zero.
    ModelPool(s32 n, s32 max_loads, s32 slotSize) {
        count = n;
        max = max_loads;
        loads = new (kLoadPoolTag) LoadPool(max, slotSize);
        slots = new (kModelPoolTag) ModelSlot[count];
        time = 0;
    }
    // Deletes the model slot array before deleting the load pool.
    ~ModelPool(void) {
        delete[] slots;
        delete loads;
    }

    // Reclaims finished unloads, tries to evict one ready model at capacity, then polls the loads.
    void Update(void);

    // Takes the first free slot for the named model; returns 0 when every slot is taken.
    ModelSlot* Acquire(const char* name, s32 arg);

    ModelSlot* slots;  // offset 0x0
    LoadPool* loads;   // offset 0x4
    s32 count;         // offset 0x8
    // Load pool capacity. At this many busy slots Update looks for a ready model to evict.
    s32 max;           // offset 0xC
    // Counts requests, to stamp the slots.
    s32 time;          // offset 0x10
};

namespace {
char kModelPoolTag[] = "modelpool";
char kLoadPoolTag[] = "loadpool";
}


// Unused: would create model slots and a separate load pool for terrain chunks (see top).
ModelPool* CreateModelPool(s32 count, s32 max, s32 slotSize) { return new ("modpool") ModelPool(count, max, slotSize); }

// Unused with zero terrain chunks. Would delete the model slot array and load pool.
void DeleteModelPool(ModelPool* pool) { delete pool; }

// Unused: counts all nonzero states after reclaiming handles. Only state 2 can be evicted (see top).
inline void ModelPool::Update(void) {
    int i;
    int busy;
    ModelSlot* oldest;
    int oldestAge;
    busy = 0;
    oldest = 0;
    oldestAge = -1;
    for (i = 0; i < count; i++) {
        ModelSlot* s = &slots[i];
        if (s->state == 3 && loads->FreeSlot(s->handle)) {
            s->state = 0;
            s->handle = -1;
        }
        if (s->state != 0) {
            busy++;
        }
        if (s->state == 2) {
            s32 age = time - s->stamp;
            if (age > oldestAge || !oldest) {
                oldestAge = age;
                oldest = s;
            }
        }
    }
    if (max - busy < 1) {
        if (oldest) {
            oldest->Unload();
        } else {
            DebugPrint("modpool: oldest_model is NULL (%d)", time);
        }
    }
    loads->Poll();
}

// Unused with zero terrain chunks. Would check for eviction before polling loads.
void UpdateModelPool(ModelPool* pool) { pool->Update(); }

// Hands the first unused slot in state 0 to name and arg and returns it, or 0 when there is none (AcquireModelSlot).
inline ModelSlot* ModelPool::Acquire(const char* name, s32 arg) {
    for (int i = 0; i < count; i++) {
        ModelSlot* s = &slots[i];
        if (!s->used && s->state == 0) {
            s->used = 1;
            s->pool = this;
            strcpy(s->name, name);
            s->arg = arg;
            return s;
        }
    }
    return 0;
}

// Unused terrain helper. Would reserve the first unused idle slot for a named model or return null if none qualifies.
ModelSlot* AcquireModelSlot(ModelPool* pool, const char* name, s32 arg) { return pool->Acquire(name, arg); }

// Unloads the model only in state 2 and marks the slot unused in every state.
void ReleaseModelSlot(ModelSlot* slot) {
    if (slot->state == 2) {
        slot->Unload();
    }
    slot->used = 0;
}

// Returns the stored instance in state 2 and -1 in every other state.
s32 GetModelSlotInstance(ModelSlot* slot) {
    if (slot->state == 2) {
        return slot->inst;
    }
    return -1;
}

void OnModelSlotLoaded(u8* data, s32 size, void* arg);

// Marks slot as just used, for Update's least-recently-used unload, and while it is in state 0 starts loading its
// 'MODL' through the pool's LoadPool (state 1, unless LoadPool::StartLoad refuses). The int is ignored.
void RequestModelSlot(ModelSlot* slot, int) {
    ModelPool* pool = slot->pool;
    slot->stamp = pool->time++;
    if (slot->state == 0) {
        u32 info = 0;
        int h = pool->loads->StartLoad(slot->name, 'MODL', &info, OnModelSlotLoaded, slot, 0, -1);
        if (h >= 0) {
            slot->handle = h;
            slot->state = 1;
        }
    }
}

// RequestModelSlot's load callback: a slot still in use takes data as its model, fixed up with display lists and
// instance 0 (state 2); a slot released meanwhile goes back to state 0. size is ignored.
void OnModelSlotLoaded(u8* data, s32 size, void* arg) {
    ModelSlot* s = (ModelSlot*)arg;
    if (s->used) {
        s->model = (ModelInfo*)data;
        mrModelFixup(s->model, s->name);
        BuildModelDisplayLists(s->model);
        s->inst = GetOrCreateModelInstance(s->name, s->model, 0, 0);
        s->state = 2;
    } else {
        s->state = 0;
        s->handle = -1;
    }
}

// Unused terrain slot query. The interlude check would count state 1 as a pending load.
s32 GetModelSlotState(ModelSlot* slot) { return slot->state; }
