// The list of up to 12 drivers for rival selection starts empty and stays empty.
// Unused: rivals are always off. Rival selection would use the list to compare opponent ratings.
// The game would also use the list to decide whether to show a rival icon above a truck and which icon to show.
// Talks to: carrival, cartags.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carreg.h"

// RegPair: game/carreg.h.
RegTable gCarRegTable;

RegUser* FindRegEntryById(RegTable* table, s32 id);

// Unused: would find the first driver on the list with this ID, or report no match.
RegUser* FindCarRegEntry(s32 id) { return FindRegEntryById(&gCarRegTable, id); }

// Unused: would return the first rating for the other driver, or zero if the rating is missing.
s32 GetRegUserRating(RegUser* u, s32 key) { return u->map.Find(key); }

// Unused: would tell whether the list marks the viewed driver as active for the rival icon check.
int IsRegUserActive(RegUser* u) { return u->active != 0; }

// Unused: would return the number stored for the viewed driver if marked active, or -1 otherwise.
// The game would compare that number with the other driver's ID only for an active entry.
// A match would select one of the two rival icons.
s32 GetRegUserSlot(RegUser* u) {
    if (u->active == 0) {
        return -1;
    } else {
        return u->slot;
    }
}

// Unused: if the list did not mark the viewed driver as active, the game would look for that driver's
// stored rival ID on the list. The other truck would get the alternate icon only if its driver's ID
// matched that listed rival ID.
int IsRegUserListed(const RegUser* u) { return FindRegEntryById(&gCarRegTable, u->regId) != 0; }

// Unused: would return the first entry with the requested driver ID, or report no match.
RegUser* FindRegEntryById(RegTable* table, s32 id) {
    for (int i = 0; i < table->count; i++) {
        if (id == table->items[i]->id) {
            return table->items[i];
        }
    }
    return 0;
}
