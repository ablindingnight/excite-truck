#ifndef GAME_IDENTEVENT_H
#define GAME_IDENTEVENT_H

// The event IdentNotify passes to every IdentRegisterCallback callback (slot, event).
enum IdentEvent {
    kIdentCleared = 0,   // the slot was cleared (IdentClearSlot)
    kIdentLoaded = 1,    // identities loaded from the memory card
    kIdentLeaving = 2,   // IdentSelectSlot, before switching slot
    kIdentSelected = 3   // IdentSelectSlot, after switching slot
};

#endif
