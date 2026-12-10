// Player profile slots ("IdentInfo", 0x8000D884-0x8000DFA8). The block is registered with the
// save system under 'Idnt'; other modules register extra per-slot fields that live after it, and
// get notified when the current slot changes. Names are guesses.
// Other modules add their per-slot fields with IdentRegisterField.
// Talks to: mcsys (save), locale; used by driver, achieve, stats and the menus.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/identevent.h"
#include "game/mcchunk.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
const char* GetLocalizedString(const char* key);  // localize
void* MemAllocType1(const char* tag, u32 size);
void MemFreeType1(void* p);
void AddMemCardChunk(u32 code, u32, void* buf, s32 size, void (*cb)(int));
void IsCareerModeActive(void);
}

typedef void (*IdentCallback)(int slot, int event);
typedef void (*IdentFieldClear)(void);

#define NUM_SLOTS 4
#define NAME_LEN 0x12

struct IdentSlot {
    s32 state;            // offset 0x0 (0 empty, 1 loaded, 2 in use)
    char name[NAME_LEN];  // offset 0x4
};

struct IdentInfo {
    s32 current;                          // offset 0x0
    IdentSlot slots[NUM_SLOTS];           // offset 0x4
    char default_names[NUM_SLOTS][NAME_LEN];  // offset 0x64
    s32 unkAC[NUM_SLOTS];                 // offset 0xAC
};

struct IdentField {
    s32 unk0;
    s32 unk4;
    void** ptr;              // offset 0x8, set to this slot's copy
    u32 size;                // offset 0xC
    IdentFieldClear clear;   // offset 0x10
    u32 offset;              // offset 0x14
};

s32 gIdentCallbackCount;
s32 gIdentFieldCount;
void* gIdentInfoPtr;
IdentInfo* gIdentInfoData;
u8 gIdentInitialized;
u32 gIdentInfoSize = sizeof(IdentInfo);
IdentCallback gIdentCallbacks[10];
IdentField gIdentFields[4];

void IdentResetAll(void);
void IdentSelectSlot(int slot);
void IdentClearSlot(void);
void IdentNotify(int event);
void IdentSaveEvent(int event);

void IdentRegisterField(s32 a, s32 b, void** ptr, u32 size, IdentFieldClear clear) {
    IdentField* f = &gIdentFields[gIdentFieldCount];

    f->unk0 = a;
    f->unk4 = b;
    f->ptr = ptr;
    f->size = size;
    f->clear = clear;
    gIdentFieldCount++;
    f->offset = gIdentInfoSize;
    gIdentInfoSize += size * NUM_SLOTS;
}

void IdentInit(void) {
    gIdentInitialized = 1;
    gIdentInfoPtr = MemAllocType1("IdentInfo", gIdentInfoSize);
    AddMemCardChunk('Idnt', 2, gIdentInfoPtr, gIdentInfoSize, IdentSaveEvent);
    gIdentInfoData = (IdentInfo*)gIdentInfoPtr;
    IdentResetAll();
    for (int i = NUM_SLOTS - 1; i >= 0; i--) {
        IdentSelectSlot(i);
        IdentClearSlot();
    }
}

void IdentShutdown(void) {
    gIdentInfoData = NULL;
    MemFreeType1(gIdentInfoPtr);
    gIdentInfoPtr = NULL;
}

void IdentSelectSlot(int slot) {
    IdentField* f;
    int i;

    IdentNotify(kIdentLeaving);
    gIdentInfoData->current = slot;
    for (i = 0, f = gIdentFields; i < gIdentFieldCount; i++, f++) {
        *f->ptr = (u8*)gIdentInfoPtr + f->offset + f->size * gIdentInfoData->current;
    }
    IdentNotify(kIdentSelected);
}

int IdentGetCurrentSlot(void) {
    return gIdentInfoData->current;
}

void IdentSetSlotName(const char* name) {
    gIdentInfoData->slots[gIdentInfoData->current].state = 2;
    int n = NAME_LEN;
    char* dst = gIdentInfoData->slots[gIdentInfoData->current].name;
    while ((*dst++ = *name++) != '\0') {
        if (--n <= 0) {
            dst[-1] = '\0';
            return;
        }
    }
}

void IdentClearSlot(void) {
    IdentField* f;
    int i;

    gIdentInfoData->slots[gIdentInfoData->current].state = 0;
    IdentNotify(kIdentCleared);
    for (i = 0, f = gIdentFields; i < gIdentFieldCount; f++, i++) {
        memset(*f->ptr, 0, f->size);
        if (f->clear != NULL) {
            f->clear();
        }
    }
}

void IdentMarkSlotUsed(void) {
    gIdentInfoData->slots[gIdentInfoData->current].state = 2;
}

const char* IdentGetSlotName(int slot) {
    IsCareerModeActive();
    IdentSlot* s = &gIdentInfoData->slots[slot];
    if (s->state == 0) {
        return GetLocalizedString("UIProfile:EMPTY_SLOT");
    }
    return s->name;
}

BOOL IdentIsSlotUsed(int slot) {
    return gIdentInfoData->slots[slot].state == 2;
}

BOOL IdentIsSlotEmpty(int slot) {
    return gIdentInfoData->slots[slot].state == 0;
}

void IdentRegisterCallback(IdentCallback cb) {
    for (int i = 0; i < gIdentCallbackCount; i++) {
        if (gIdentCallbacks[i] == cb) {
            DebugPrint("tried to register callback at %p more than once!", cb);
            return;
        }
    }
    gIdentCallbacks[gIdentCallbackCount++] = cb;
}

void IdentSetDefaultName(const char* name, int slot) {
    SafeStrCopy(gIdentInfoData->default_names[slot], name, NAME_LEN);
}

char* IdentGetDefaultName(int slot) {
    return gIdentInfoData->default_names[slot];
}

void IdentSaveEvent(int event) {
    switch (event) {
    case kChunkLoaded:
        IdentSelectSlot(gIdentInfoData->current);
        break;
    case kChunkNotLoaded:
        IdentResetAll();
        break;
    case kChunkPreSave:
        IdentNotify(kIdentPreSave);
    case kChunkSaved:
        for (int i = 0; i < NUM_SLOTS; i++) {
            if (gIdentInfoData->slots[i].state != 0) {
                gIdentInfoData->slots[i].state = 1;
            }
        }
        break;
    case 5:
        for (int i = 0; i < NUM_SLOTS; i++) {
            if (gIdentInfoData->slots[i].state != 0) {
                gIdentInfoData->slots[i].state = 2;
            }
        }
        break;
    }
}

void IdentResetAll(void) {
    gIdentInfoData->current = 0;
    for (int i = 0; i < NUM_SLOTS; i++) {
        gIdentInfoData->slots[i].state = 0;
        SafeStrCopy(gIdentInfoData->slots[i].name, "", NAME_LEN);
    }
    for (int i = 0; i < NUM_SLOTS; i++) {
        SafeSprintf(gIdentInfoData->default_names[i], NAME_LEN, "PlayerName:%d", i + 1);
        SafeStrCopy(gIdentInfoData->default_names[i], GetLocalizedString(gIdentInfoData->default_names[i]), NAME_LEN);
        gIdentInfoData->unkAC[i] = -1;
    }
}

void IdentNotify(int event) {
    IdentCallback* cb;
    int i;

    for (i = 0, cb = gIdentCallbacks; i < gIdentCallbackCount; cb++, i++) {
        (*cb)(gIdentInfoData->current, event);
    }
}
