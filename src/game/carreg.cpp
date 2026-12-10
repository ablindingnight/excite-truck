// A registry of up to 12 objects looked up by id (0x8027ABF8-0x8027AD4C), plus small accessors on
// the registered objects. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carreg.h"

// RegEntry: game/carreg.h.
// RegPair: game/carreg.h.
// RegMap: game/carreg.h.
// RegUser: game/carreg.h.
// RegTable: game/carreg.h.
RegTable gCarRegTable;

extern "C" {

RegEntry* FindRegEntryById(RegTable* table, s32 id);

RegEntry* FindCarRegEntry(s32 id) { return FindRegEntryById(&gCarRegTable, id); }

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

RegEntry* FindRegEntryById(RegTable* table, s32 id) {
    for (int i = 0; i < table->count; i++) {
        if (id == table->items[i]->id) {
            return table->items[i];
        }
    }
    return 0;
}

}  // extern "C"
