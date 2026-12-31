// Preloaders: objects that link themselves into a list; a pass totals their sizes,
// reserves the memory and has each one load.
// Main function: LoadAllPreloaders. Used by: groundvis, tree (TreePreloader), ringchal.
#include "game/xlobj.h"
#include "game/common.h"
#include "game/moduletag.h"


#include "game/preload.h"

Preloader* gPreloadList;
u8 gPreloadersLoaded;

// Inserts this preloader at the head of the global list, linking it to the previous head.
Preloader::Preloader(void) {
    next = gPreloadList;
    gPreloadList = this;
}

// Unlinks this preloader from the gPreloadList chain.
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

// Adds up Size() over gPreloadList, calls AllocTreeShadowList with the total, calls Load() on each preloader and sets
// gPreloadersLoaded. LoadXLObjects calls it.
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

// Clears the loaded flag at ground teardown. Nothing reads it and the preloader list stays linked.
void ResetPreloaders(void) { gPreloadersLoaded = 0; }
