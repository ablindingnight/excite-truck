// A registry of up to 12 objects looked up by id, plus small accessors on the registered objects.
// Called by: carrival, cartags. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carreg.h"

// RegPair: game/carreg.h.
RegTable gCarRegTable;

extern "C" {

RegUser* FindRegEntryById(RegTable* table, s32 id);

RegUser* FindCarRegEntry(s32 id) { return FindRegEntryById(&gCarRegTable, id); }

s32 GetRegUserRating(RegUser* u, s32 key) { return u->map.Find(key); }

int IsRegUserActive(RegUser* u) { return u->active != 0; }

s32 GetRegUserSlot(RegUser* u) {
    if (u->active == 0) {
        return -1;
    } else {
        return u->slot;
    }
}

int IsRegUserListed(const RegUser* u) { return FindRegEntryById(&gCarRegTable, u->regId) != 0; }

RegUser* FindRegEntryById(RegTable* table, s32 id) {
    for (int i = 0; i < table->count; i++) {
        if (id == table->items[i]->id) {
            return table->items[i];
        }
    }
    return 0;
}

}  // extern "C"
