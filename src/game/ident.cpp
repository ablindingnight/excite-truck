// Player profile slots ("IdentInfo"). The block is registered with the
// save system under 'Idnt'; other modules register extra per-slot fields that live after it, and
// get notified when the current slot changes.
// Other modules add their per-slot fields with IdentRegisterField.
// Talks to: mcsys (save), locale; used by driver, achieve, stats and the menus.
#include <string.h>
#include "game/common.h"
#include "game/popwarn.h"
#include "game/ident.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/identevent.h"
#include "game/mcchunk.h"
#include "game/mcsys.h"




#define NAME_LEN 0x12

struct IdentSlot {
    // 0 empty; 1 filled, unchanged since the last save or load (a save always stores 1, see IdentSaveEvent); 2 filled
    // and named or given new results since (IdentSetSlotName, IdentMarkSlotUsed).
    s32 state;            // offset 0x0 (0 empty, 1 loaded, 2 in use)
    // Profile name, up to 17 bytes.
    char name[NAME_LEN];  // offset 0x4
};

struct IdentInfo {
    s32 current;                          // offset 0x0
    IdentSlot slots[kIdentitySlotCount];           // offset 0x4
    // Unused: the fallback name per slot. IdentResetAll sets the text of "PlayerName:N", which no US language file
    // has, so "???". Only unused paths read it (profile.cpp InitializeProfileSlot, popwarn.cpp MenuDoDemo case 11,
    // nameent.cpp EditDefaultPlayerName) or replace it (IdentSetDefaultName, from EditDefaultPlayerName).
    char default_names[kIdentitySlotCount][NAME_LEN];  // offset 0x64
    s32 unkAC[kIdentitySlotCount];                 // offset 0xAC: written, never read
};

struct IdentField {
    s32 tag;  // written, never read
    // IdentRegisterField's second argument (driver.cpp passes 1); never read.
    s32 unk4;
    void** ptr;              // offset 0x8, set to this slot's copy
    // Bytes per slot.
    u32 size;                // offset 0xC
    // Run by IdentClearSlot after zeroing the current copy; may be NULL.
    IdentFieldClear clear;   // offset 0x10
    // Offset of slot 0's copy in the block; slot i's is size * i further.
    u32 offset;              // offset 0x14
};

s32 gIdentCallbackCount;
s32 gIdentFieldCount;
IdentInfo* gIdentInfoPtr;
IdentInfo* gIdentInfoData;
u8 gIdentInitialized;  // written, never read
u32 gIdentInfoSize = sizeof(IdentInfo);
IdentCallback gIdentCallbacks[10];
IdentField gIdentFields[4];

void IdentResetAll(void);
void IdentNotify(int event);
void IdentSaveEvent(int event);

// Reserves size bytes for every slot after the base block for another module; *ptr is pointed at the current slot's
// copy whenever the slot changes.
void IdentRegisterField(s32 a, s32 b, void** ptr, u32 size, IdentFieldClear clear) {
    IdentField* f = &gIdentFields[gIdentFieldCount];

    f->tag = a;
    f->unk4 = b;
    f->ptr = ptr;
    f->size = size;
    f->clear = clear;
    gIdentFieldCount++;
    f->offset = gIdentInfoSize;
    gIdentInfoSize += size * kIdentitySlotCount;
}

// Allocates the block, adds it to the memory card system as chunk 'Idnt', and clears every slot.
void IdentInit(void) {
    gIdentInitialized = 1;
    gIdentInfoPtr = (IdentInfo*)MemAlloc("IdentInfo", gIdentInfoSize);
    AddMemCardChunk('Idnt', 2, gIdentInfoPtr, gIdentInfoSize, IdentSaveEvent);
    gIdentInfoData = gIdentInfoPtr;
    IdentResetAll();
    for (int i = kIdentitySlotCount - 1; i >= 0; i--) {
        IdentSelectSlot(i);
        IdentClearSlot();
    }
}

// Clears the active identity data pointer, frees the identity block and clears its owner pointer.
void IdentShutdown(void) {
    gIdentInfoData = NULL;
    MemFreeType1(gIdentInfoPtr);
    gIdentInfoPtr = NULL;
}

// Notifies "leaving", makes slot current, points every added field at that slot's copy, then notifies
// "selected".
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

// Returns the index of the currently selected identity slot.
int IdentGetCurrentSlot(void) {
    return gIdentInfoData->current;
}

// Marks the current identity slot used and copies the supplied name into its 18-byte buffer.
void IdentSetSlotName(const char* name) {
    gIdentInfoData->slots[gIdentInfoData->current].state = 2;
    SafeStrCopy(gIdentInfoData->slots[gIdentInfoData->current].name, name, NAME_LEN);
}

// Marks the current slot empty, notifies "cleared", zeroes every added field and calls its clear function.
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

// Marks the current identity slot used by setting its state to 2.
void IdentMarkSlotUsed(void) {
    gIdentInfoData->slots[gIdentInfoData->current].state = 2;
}

// The slot's name, or the localized "empty slot" text when it is empty. The IsCareerModeActive result is not used.
const char* IdentGetSlotName(int slot) {
    IsCareerModeActive();
    IdentSlot* s = &gIdentInfoData->slots[slot];
    if (s->state == 0) {
        return GetLocalizedString("UIProfile:EMPTY_SLOT");
    }
    return s->name;
}

// Returns true only for a slot in state 2: named or given new results since the last save or load (see IdentSlot).
BOOL IdentIsSlotUsed(int slot) {
    return gIdentInfoData->slots[slot].state == 2;
}

// Returns true only for an identity slot in state 0, the empty state.
BOOL IdentIsSlotEmpty(int slot) {
    return gIdentInfoData->slots[slot].state == 0;
}

// Achievements and audio register for profile events here.
// Each callback gets a single entry.
void IdentRegisterCallback(IdentCallback cb) {
    for (int i = 0; i < gIdentCallbackCount; i++) {
        if (gIdentCallbacks[i] == cb) {
            DebugPrint("tried to register callback at %p more than once!", cb);
            return;
        }
    }
    gIdentCallbacks[gIdentCallbackCount++] = cb;
}

// Unused: only nameent.cpp EditDefaultPlayerName calls it, from the uncalled RunOptionsScreen. Copies the supplied
// name into the slot's default name buffer with a limit of NAME_LEN.
void IdentSetDefaultName(const char* name, int slot) {
    SafeStrCopy(gIdentInfoData->default_names[slot], name, NAME_LEN);
}

// Unused: its callers never run (profile.cpp InitializeProfileSlot, popwarn.cpp MenuDoDemo case 11, nameent.cpp
// EditDefaultPlayerName). Returns a writable pointer to the slot's stored default name.
char* IdentGetDefaultName(int slot) {
    return gIdentInfoData->default_names[slot];
}

// Reacts to the memory card events: after a load it reselects the current slot; when the chunk was not loaded it
// resets everything; before a save it notifies the callbacks and then, like after a save, sets every non-empty slot
// to state 1. The case 5 branch, which would set them to 2, never runs: mcsys.cpp sends only events 0-4 (mcchunk.h).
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
        for (int i = 0; i < kIdentitySlotCount; i++) {
            if (gIdentInfoData->slots[i].state != 0) {
                gIdentInfoData->slots[i].state = 1;
            }
        }
        break;
    case 5:
        for (int i = 0; i < kIdentitySlotCount; i++) {
            if (gIdentInfoData->slots[i].state != 0) {
                gIdentInfoData->slots[i].state = 2;
            }
        }
        break;
    }
}

// Empties and blanks every slot, makes slot 0 current and sets each default name to the localized text of
// "PlayerName:N" (N from 1): "???", as no US language file has that key (locale.cpp GetLocalizedString).
void IdentResetAll(void) {
    gIdentInfoData->current = 0;
    for (int i = 0; i < kIdentitySlotCount; i++) {
        gIdentInfoData->slots[i].state = 0;
        SafeStrCopy(gIdentInfoData->slots[i].name, "", NAME_LEN);
    }
    for (int i = 0; i < kIdentitySlotCount; i++) {
        SafeSprintf(gIdentInfoData->default_names[i], NAME_LEN, "PlayerName:%d", i + 1);
        SafeStrCopy(gIdentInfoData->default_names[i], GetLocalizedString(gIdentInfoData->default_names[i]), NAME_LEN);
        gIdentInfoData->unkAC[i] = -1;
    }
}

// Calls every callback with the current slot and the event.
void IdentNotify(int event) {
    IdentCallback* cb;
    int i;

    for (i = 0, cb = gIdentCallbacks; i < gIdentCallbackCount; cb++, i++) {
        (*cb)(gIdentInfoData->current, event);
    }
}
