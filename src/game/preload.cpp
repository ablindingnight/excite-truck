// Sets aside space for tree shadows and Ring Challenge ground markings when the track loads.
// The game counts a shadow for each placed tree whose type has a shadow.
// In Ring Challenge the game also counts red arrows and chalk markings in every set of objects,
// including sets that have yet to appear.
// Once the total is known, the game makes one shared list and fills it in a second pass.
// Both passes visit the most recently added loading job first. Each job leaves the loading order when destroyed.
// Talks to: groundvis, tree, ringchal, xlobj.
#include "game/xlobj.h"
#include "game/common.h"
#include "game/moduletag.h"


#include "game/preload.h"

Preloader* gPreloadList;
u8 gPreloadersLoaded;

// Adds the newest job at the front. Both the counting pass and the loading pass start there.
Preloader::Preloader(void) {
    next = gPreloadList;
    gPreloadList = this;
}

// Removes this job and leaves the others in order.
Preloader::~Preloader(void) {
    Preloader* p;
    Preloader** pp = &gPreloadList;
    for (; (p = *pp) != 0; pp = &p->next) {
        if (p == this) {
            *pp = p->next;
            break;
        }
    }
}

// Counts shadows and markings before reserving space for them. Then each job adds its share.
// After the loading pass the game marks loading complete, though nothing reads that mark.
void LoadAllPreloaders(void) {
    int total = 0;
    for (Preloader* p = gPreloadList; p; p = p->next) {
        total += p->Size();
    }
    AllocTreeShadowList(total);
    for (Preloader* q = gPreloadList; q; q = q->next) {
        q->Load();
    }
    gPreloadersLoaded = 1;
}

// Runs but does nothing: this step clears an unread completion mark and leaves any remaining jobs in place.
void ResetPreloaders(void) { gPreloadersLoaded = 0; }
