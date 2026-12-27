// A registry of up to 12 objects looked up by id, plus small accessors on the registered objects.
// Called by: carrival, cartags.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carreg.h"

// RegPair: game/carreg.h.
RegTable gCarRegTable;

RegUser* FindRegEntryById(RegTable* table, s32 id);

RegUser* FindCarRegEntry(s32 id) { return FindRegEntryById(&gCarRegTable, id); }

s32 GetRegUserRating(RegUser* u, s32 key) { return u->map.Find(key); }

int IsRegUserActive(RegUser* u) { return u->active != 0; }

// DrawCarPlaceTags gets the active user's slot, or -1 for an inactive user.
s32 GetRegUserSlot(RegUser* u) {
    if (u->active == 0) {
        return -1;
    } else {
        return u->slot;
    }
}

int IsRegUserListed(const RegUser* u) { return FindRegEntryById(&gCarRegTable, u->regId) != 0; }

// FindCarRegEntry and IsRegUserListed use the first matching ID in the table.
// A missing ID returns null.
RegUser* FindRegEntryById(RegTable* table, s32 id) {
    for (int i = 0; i < table->count; i++) {
        if (id == table->items[i]->id) {
            return table->items[i];
        }
    }
    return 0;
}
