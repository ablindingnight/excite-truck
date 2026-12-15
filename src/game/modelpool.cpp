// Model pool (0x802CE3A4-0x802CE860): a fixed set of model slots streamed in through a LoadPool,
// evicting the least recently used loaded model when every slot is busy. Names are guesses.
// Allocation tag "modpool". Talks to: loadpool, model.
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"

extern "C" {
void FreeModelPrims(s32 model);
void ReleaseModel(s32 inst);
void mrModelFixup(u8* info, const char* name);
void BuildModelDisplayLists(s32 model);
s32 GetOrCreateModelInstance(const char* name, s32 model, int a, int b);
}

#include "game/loadpool.h"

typedef void (*LoadCallback)(u8* data, s32 size, void* arg);

extern "C" {
LoadPool* InitializeLoadPool(LoadPool* pool, s32 count, s32 slotSize);
void PollLoadPool(LoadPool* pool);
int StartPoolLoad(LoadPool* pool, const char* name, u32 type, u32* info, LoadCallback cb, void* arg, s32 offset,
                s32 size);
int FreeLoadPoolSlot(LoadPool* pool, int i);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

namespace {
extern char kModelPoolTag[];
extern char kLoadPoolTag[];
}

struct ModelPool;

struct ModelSlot {
    ModelSlot(void) {
        pool = 0;
        used = 0;
        state = 0;
        inst = -1;
        model = 0;
        handle = -1;
        stamp = -1;
    }
    void Unload(void) {
        if (state == 2) {
            FreeModelPrims(model);
            ReleaseModel(inst);
            inst = -1;
            model = 0;
            state = 3;
        }
    }

    u8 used;          // offset 0x0
    ModelPool* pool;  // offset 0x4
    char name[0x20];  // offset 0x8
    s32 arg;          // offset 0x28
    s32 handle;       // offset 0x2C
    s32 model;        // offset 0x30
    s32 inst;         // offset 0x34
    s32 state;        // offset 0x38 (0 free, 1 loading, 2 loaded, 3 unloading)
    s32 stamp;        // offset 0x3C
};

struct ModelPool {
    ModelPool(s32 n, s32 max_loads, s32 slotSize) {
        count = n;
        max = max_loads;
        LoadPool* lp = (LoadPool*)operator new(0x10, kLoadPoolTag);
        loads = lp ? InitializeLoadPool(lp, max, slotSize) : lp;
        slots = new (kModelPoolTag) ModelSlot[count];
        time = 0;
    }
    ~ModelPool(void) {
        delete[] slots;
        delete loads;
    }

    // Ages the slots and unloads the oldest loaded model when every slot is busy.
    void Update(void);

    ModelSlot* slots;  // offset 0x0
    LoadPool* loads;   // offset 0x4
    s32 count;         // offset 0x8
    s32 max;           // offset 0xC
    s32 time;          // offset 0x10
};

namespace {
char kModelPoolTag[] = "modelpool";
char kLoadPoolTag[] = "loadpool";
}


extern "C" {

// Create matches with the null-or-init ternary in the ctor.
ModelPool* CreateModelPool(s32 count, s32 max, s32 slotSize) { return new ("modpool") ModelPool(count, max, slotSize); }

void DeleteModelPool(ModelPool* pool) { delete pool; }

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
        if (s->state == 3 && FreeLoadPoolSlot(loads, s->handle)) {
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
    PollLoadPool(loads);
}

void UpdateModelPool(ModelPool* pool) { pool->Update(); }

ModelSlot* AcquireModelSlot(ModelPool* pool, const char* name, s32 arg) {
    ModelSlot* s;
    for (int i = 0; i < pool->count; i++) {
        s = &pool->slots[i];
        if (!s->used && s->state == 0) {
            s->used = 1;
            s->pool = pool;
            strcpy(s->name, name);
            s->arg = arg;
            goto found;
        }
    }
    s = 0;
found:
    return s;
}

void ReleaseModelSlot(ModelSlot* slot) {
    if (slot->state == 2) {
        slot->Unload();
    }
    slot->used = 0;
}

s32 GetModelSlotInstance(ModelSlot* slot) {
    if (slot->state == 2) {
        return slot->inst;
    }
    return -1;
}

void OnModelSlotLoaded(u8* data, s32 size, void* arg);

void RequestModelSlot(ModelSlot* slot, int) {
    ModelPool* pool = slot->pool;
    slot->stamp = pool->time++;
    if (slot->state == 0) {
        u32 info = 0;
        int h = StartPoolLoad(pool->loads, slot->name, 'MODL', &info, OnModelSlotLoaded, slot, 0, -1);
        if (h >= 0) {
            slot->handle = h;
            slot->state = 1;
        }
    }
}

void OnModelSlotLoaded(u8* data, s32 size, void* arg) {
    ModelSlot* s = (ModelSlot*)arg;
    if (s->used) {
        s->model = (s32)data;
        mrModelFixup(data, s->name);
        BuildModelDisplayLists(s->model);
        s->inst = GetOrCreateModelInstance(s->name, s->model, 0, 0);
        s->state = 2;
    } else {
        s->state = 0;
        s->handle = -1;
    }
}

s32 GetModelSlotState(ModelSlot* slot) { return slot->state; }

}  // extern "C"
